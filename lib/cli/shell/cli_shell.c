#include "cli_shell.h"
#include "cli_shell_i.h"
#include "../cli_ansi.h"
#include "../cli_registry_i.h"
#include "../cli_command.h"
#include "cli_shell_line.h"
#include "cli_shell_completions.h"
#include <stdio.h>
#include <m-array.h>
#include <containers/pipe.h>
#include <toolbox/api_lock.h>

#define TAG "CliShell"

#define ANSI_TIMEOUT_MS 10
#define API_Q_SIZE      4

#define STACK_SIZE (4 * 1024U)

#define OWN_REGISTRY_IDX (CLI_SHELL_INTERNAL_REGISTRY_CNT - 1)

typedef enum {
    CliShellComponentCompletions,
    CliShellComponentLine,
    CliShellComponentMAX, //<! do not use
} CliShellComponent;

CliShellKeyComboSet* component_key_combo_sets[] = {
    [CliShellComponentCompletions] = &cli_shell_completions_key_combo_set,
    [CliShellComponentLine] = &cli_shell_line_key_combo_set,
};
static_assert(CliShellComponentMAX == COUNT_OF(component_key_combo_sets));

typedef enum {
    CliShellApiRequestTypeNotification,
} CliShellApiRequestType;

typedef struct {
    CliShellApiRequestType type;
    FuriApiLock api_lock;
    union {
        FuriString* notification;
    };
} CliShellApiRequest;

struct CliShell {
    // Managed by external thread
    const CliShellConfig* config;
    void* initial_context;
    void* context;

    // Managed by us
    FuriThread* thread;
    FuriEventLoop* event_loop;

    FuriMessageQueue* api_queue;

    CliAnsiParser* ansi_parser;
    FuriEventLoopTimer* ansi_parsing_timer;

    void* components[CliShellComponentMAX];

    CliRegistry* registries[CLI_SHELL_INTERNAL_REGISTRY_CNT];

    // Managed by either thread depending on configuration
    bool free_pipe_on_exit;
    PipeSide* pipe;
};

typedef struct {
    CliRegistryCommand* command;
    PipeSide* pipe;
    FuriString* args;
} CliCommandThreadData;

static void cli_shell_data_available(PipeSide* pipe, void* context);
static void cli_shell_pipe_broken(PipeSide* pipe, void* context);

static void cli_shell_install_pipe(CliShell* shell) {
    pipe_install_as_stdio(shell->pipe);
    pipe_attach_to_event_loop(shell->pipe, shell->event_loop);
    pipe_set_callback_context(shell->pipe, shell);
    pipe_set_data_arrived_callback(shell->pipe, cli_shell_data_available, 0);
    pipe_set_broken_callback(shell->pipe, cli_shell_pipe_broken, 0);
}

static void cli_shell_detach_pipe(CliShell* shell) {
    pipe_detach_from_event_loop(shell->pipe);
    furi_thread_set_stdin_callback(NULL, NULL);
    furi_thread_set_stdout_callback(NULL, NULL);
}

// =================
// Built-in commands
// =================

void cli_command_help(PipeSide* pipe, FuriString* args, void* context) {
    UNUSED(pipe);
    UNUSED(args);
    CliShell* shell = context;

    const size_t columns = 3;

    printf("Available commands:\r\n" ANSI_FG_GREEN);
    size_t total_count = 0;

    for(size_t r = 0; r < CLI_SHELL_INTERNAL_REGISTRY_CNT; r++) {
        CliRegistry* registry = shell->registries[r];
        if(!registry) continue;
        
        cli_registry_lock(registry);
        CliCommandDict_t* commands = cli_registry_get_commands(registry);
        for
            M_EACH(item, *commands, CliCommandDict_t) {
                printf("%-30s", furi_string_get_cstr(item->key));
                if(total_count % columns == columns - 1) printf("\r\n");
                total_count++;
            }
        cli_registry_unlock(registry);
    }
}

void cli_command_exit(PipeSide* pipe, FuriString* args, void* context) {
    UNUSED(pipe);
    UNUSED(args);
    CliShell* shell = context;
    cli_shell_line_set_about_to_exit(shell->components[CliShellComponentLine]);
    furi_event_loop_stop(shell->event_loop);
}

// ==================
// Internal functions
// ==================

static int32_t cli_command_thread(void* context) {
    CliCommandThreadData* thread_data = context;
    if(!(thread_data->command->flags & CliCommandFlagDontAttachStdio))
        pipe_install_as_stdio(thread_data->pipe);

    thread_data->command->execute_callback(
        thread_data->pipe, thread_data->args, thread_data->command->context);

    fflush(stdout);
    return 0;
}

void cli_shell_execute_command(CliShell* shell, FuriString* command) {
    // split command into command and args
    size_t space = furi_string_search_char(command, ' ');
    if(space == FURI_STRING_FAILURE) space = furi_string_size(command);
    FuriString* command_name = furi_string_alloc_set(command);
    furi_string_left(command_name, space);
    FuriString* args = furi_string_alloc_set(command);
    furi_string_right(args, space + 1);

    CliRegistryCommand command_data = {0};

    do {
        // find handler
        for(size_t i = 0; i < CLI_SHELL_INTERNAL_REGISTRY_CNT; i++) {
            CliRegistry* registry = shell->registries[i];
            if(!registry) continue;
            if(cli_registry_get_command(registry, command_name, &command_data)) break;
        }
        if(!command_data.execute_callback) {
            printf(
                ANSI_FG_RED "could not find command `%s`, try `help`" ANSI_RESET,
                furi_string_get_cstr(command_name));
            break;
        }

        // platform cmd_setup
        const char* platform_error_message = NULL;
        if(shell->config->cmd_setup) {
            platform_error_message = shell->config->cmd_setup(shell->context, furi_string_get_cstr(command), command_data.flags);
        }
        if(platform_error_message) {
            printf(ANSI_FG_RED "command is currently not permitted to run: %s" ANSI_RESET, platform_error_message);
            break;
        }

        // exclusivity flag
        if(command_data.run_semaphore) {
            if(furi_semaphore_acquire(command_data.run_semaphore, 0) != FuriStatusOk) {
                printf(
                    ANSI_FG_RED
                    "command `%s` is already running somewhere in another shell, it can have at most 1 consecutive instance" ANSI_RESET,
                    furi_string_get_cstr(command_name));
                break;
            }
        }

        if(command_data.flags & CliCommandFlagUseShellThread) {
            // run command in this thread
            command_data.execute_callback(shell->pipe, args, command_data.context);
        } else {
            // run command in separate thread
            cli_shell_detach_pipe(shell);
            CliCommandThreadData thread_data = {
                .command = &command_data,
                .pipe = shell->pipe,
                .args = args,
            };
            FuriThread* thread = furi_thread_alloc_ex(
                furi_string_get_cstr(command_name),
                command_data.stack_depth,
                cli_command_thread,
                &thread_data);
            furi_thread_start(thread);
            furi_thread_join(thread);
            furi_thread_free(thread);
            cli_shell_install_pipe(shell);
        }
        if(command_data.run_semaphore) {
            furi_semaphore_release(command_data.run_semaphore);
        }

        printf(ANSI_RESET);
        fflush(stdout);

        // platform cmd_teardown
        if(shell->config->cmd_teardown) {
            shell->config->cmd_teardown(shell->context);
        }
    } while(0);

    furi_string_free(command_name);
    furi_string_free(args);
}

const char* cli_shell_get_prompt(CliShell* shell) {
    furi_assert(shell);
    return shell->config->prompt;
}

CliShellFlag cli_shell_get_flags(CliShell* shell) {
    furi_assert(shell);
    return shell->config->flags;
}

// ==============
// Event handlers
// ==============

static void cli_shell_api_request(FuriEventLoopObject* object, void* context) {
    CliShell* shell = context;
    FuriMessageQueue* api_queue = object;

    CliShellApiRequest request;
    furi_check(furi_message_queue_get(api_queue, &request, 0) == FuriStatusOk);

    switch(request.type) {
    case CliShellApiRequestTypeNotification: {
        const char* tag = shell->config->prompt ? shell->config->prompt : "notification";
        printf(ANSI_CURSOR_HOR_POS("1"));

        size_t position = 0;
        while(1) {
            size_t newline_pos = furi_string_search_str(request.notification, "\r\n", position);

            FuriString* line = furi_string_alloc_set(request.notification);
            // guarantees that we can use the error value as an index well beyond the bounds of any string
            static_assert(FURI_STRING_FAILURE == ((size_t)-1));
            furi_string_mid(line, position, newline_pos - position);
            printf(
                ANSI_FG_BR_CYAN
                "[%s]" ANSI_RESET
                " %s" ANSI_RESET ANSI_ERASE_LINE(ANSI_ERASE_FROM_CURSOR_TO_END) "\r\n",
                tag,
                furi_string_get_cstr(line));
            furi_string_free(line);

            if(newline_pos == FURI_STRING_FAILURE) break;
            position = newline_pos + 2;
        };

        cli_shell_line_full_rerender(shell->components[CliShellComponentLine]);
        cli_shell_completions_full_rerender(shell->components[CliShellComponentCompletions]);
        break;
    }
    }

    api_lock_unlock(request.api_lock);
}

static void
    cli_shell_process_parser_result(CliShell* shell, CliAnsiParserResult parse_result) {
    if(!parse_result.is_done) return;
    CliKeyCombo key_combo = parse_result.result;
    if(key_combo.key == CliKeyUnrecognized) return;

    for(size_t i = 0; i < CliShellComponentMAX; i++) { // -V1008
        CliShellKeyComboSet* set = component_key_combo_sets[i];
        void* component_context = shell->components[i];

        for(size_t j = 0; j < set->count; j++) {
            if(set->records[j].combo.modifiers == key_combo.modifiers &&
               set->records[j].combo.key == key_combo.key)
                if(set->records[j].action(key_combo, component_context)) return;
        }

        if(set->fallback)
            if(set->fallback(key_combo, component_context)) return;
    }
}

static void cli_shell_pipe_broken(PipeSide* pipe, void* context) {
    // allow commands to be processed before we stop the shell
    if(pipe_bytes_available(pipe)) return;

    CliShell* shell = context;
    furi_event_loop_stop(shell->event_loop);
}

static void cli_shell_data_available(PipeSide* pipe, void* context) {
    UNUSED(pipe);
    CliShell* shell = context;

    furi_event_loop_timer_start(shell->ansi_parsing_timer, furi_ms_to_ticks(ANSI_TIMEOUT_MS));

    // process ANSI escape sequences
    int c = getchar();
    furi_assert(c >= 0);
    cli_shell_process_parser_result(shell, cli_ansi_parser_feed(shell->ansi_parser, c));
}

static void cli_shell_timer_expired(void* context) {
    CliShell* shell = context;
    cli_shell_process_parser_result(
        shell, cli_ansi_parser_feed_timeout(shell->ansi_parser));
}

// ===========
// Thread code
// ===========

static void cli_shell_init(CliShell* shell) {
    CliRegistry* own_registry = cli_registry_alloc();
    shell->registries[OWN_REGISTRY_IDX] = own_registry;

    cli_registry_add_command(
        own_registry,
        "help",
        CliCommandFlagUseShellThread | CliCommandFlagShellInternal,
        cli_command_help,
        shell);
    cli_registry_add_command(
        own_registry,
        "?",
        CliCommandFlagUseShellThread | CliCommandFlagShellInternal,
        cli_command_help,
        shell);
    if(!(shell->config->flags & CliShellFlagNonExitable)) {
        cli_registry_add_command(
            own_registry,
            "exit",
            CliCommandFlagUseShellThread | CliCommandFlagShellInternal,
            cli_command_exit,
            shell);
    }

    shell->ansi_parser = cli_ansi_parser_alloc();

    shell->event_loop = furi_event_loop_alloc();
    shell->ansi_parsing_timer = furi_event_loop_timer_alloc(
        shell->event_loop, cli_shell_timer_expired, FuriEventLoopTimerTypeOnce, shell);

    furi_event_loop_subscribe_message_queue(
        shell->event_loop, shell->api_queue, FuriEventLoopEventIn, cli_shell_api_request, shell);

    cli_shell_install_pipe(shell);

    if(shell->config->setup) {
        shell->context = shell->config->setup(shell, shell->initial_context);
    }

    shell->components[CliShellComponentLine] = cli_shell_line_alloc(shell);
    shell->components[CliShellComponentCompletions] = cli_shell_completions_alloc(
        shell->registries, shell, shell->components[CliShellComponentLine]);
}

static void cli_shell_deinit(CliShell* shell) {
    if(shell->config->teardown) {
        shell->config->teardown(shell->context);
    }

    furi_event_loop_unsubscribe(shell->event_loop, shell->api_queue);

    cli_shell_completions_free(shell->components[CliShellComponentCompletions]);
    cli_shell_line_free(shell->components[CliShellComponentLine]);

    cli_shell_detach_pipe(shell);
    furi_event_loop_timer_free(shell->ansi_parsing_timer);
    furi_event_loop_free(shell->event_loop);
    cli_ansi_parser_free(shell->ansi_parser);

    cli_registry_free(shell->registries[OWN_REGISTRY_IDX]);

    if(shell->free_pipe_on_exit) pipe_free(shell->pipe);
}

static int32_t cli_shell_thread(void* context) {
    CliShell* shell = context;

    // Sometimes, the other side closes the pipe even before our thread is started. Although the
    // rest of the code will eventually find this out if this check is removed, there's no point in
    // wasting time.
    if(pipe_state(shell->pipe) == PipeStateBroken) return 0;

    cli_shell_init(shell);
    cli_shell_line_prompt(shell->components[CliShellComponentLine]);

    FURI_LOG_D(TAG, "Started");
    furi_event_loop_run(shell->event_loop);
    FURI_LOG_D(TAG, "Stopped");

    cli_shell_deinit(shell);
    return 0;
}

// ==========
// Public API
// ==========

static void cli_shell_api_call(CliShell* shell, CliShellApiRequest* request) {
    request->api_lock = api_lock_alloc_locked();
    furi_check(furi_message_queue_put(shell->api_queue, request, 0) == FuriStatusOk);
    api_lock_wait_unlock_and_free(request->api_lock);
}

CliShell* cli_shell_alloc(const CliShellConfig* config, void* context, PipeSide* pipe) {
    furi_check(config);
    furi_check(pipe);

    CliShell* shell = malloc(sizeof(CliShell));
    *shell = (CliShell){
        .config = config,
        .initial_context = context,
        .pipe = pipe,
        .api_queue = furi_message_queue_alloc(API_Q_SIZE, sizeof(CliShellApiRequest)),
    };

    shell->thread = furi_thread_alloc_ex("CliShell", STACK_SIZE, cli_shell_thread, shell);

    return shell;
}

void cli_shell_free(CliShell* shell) {
    furi_check(shell);
    furi_message_queue_free(shell->api_queue);
    furi_thread_free(shell->thread);
    free(shell);
}

void cli_shell_start(CliShell* shell) {
    furi_check(shell);
    furi_thread_start(shell->thread);
}

void cli_shell_join(CliShell* shell) {
    furi_check(shell);
    furi_thread_join(shell->thread);
}

void cli_shell_free_pipe_on_exit(CliShell* shell) {
    furi_check(shell);
    furi_check(furi_thread_get_state(shell->thread) == FuriThreadStateStopped);
    shell->free_pipe_on_exit = true;
}

void cli_shell_notification_print(CliShell* shell, FuriString* string) {
    CliShellApiRequest request = {
        .type = CliShellApiRequestTypeNotification,
        .notification = string,
    };
    cli_shell_api_call(shell, &request);
}

FuriEventLoop* cli_shell_get_event_loop(CliShell* shell) {
    furi_check(shell);
    furi_check(furi_thread_get_current_id() == furi_thread_get_id(shell->thread));
    return shell->event_loop;
}

void cli_shell_add_registry(CliShell* shell, CliRegistry* registry) {
    furi_check(shell);
    furi_check(furi_thread_get_current_id() == furi_thread_get_id(shell->thread));

    for(size_t i = 0; i < CLI_SHELL_INTERNAL_REGISTRY_CNT; i++) {
        CliRegistry** slot = &shell->registries[i];
        if(!*slot) {
            *slot = registry;
            return;
        }
    }

    furi_crash("All `CLI_SHELL_REGISTRY_CNT` registry slots taken");
}
