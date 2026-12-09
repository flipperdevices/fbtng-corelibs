#pragma once

#include <furi.h>
#include <containers/pipe.h>
#include "../cli_registry.h"

#ifdef __cplusplus
extern "C" {
#endif

// ==========================
// API for configuring shells
// ==========================

/**
 * @brief How many registries (max) the shell can know about
 */
#define CLI_SHELL_REGISTRY_CNT 2

typedef struct CliShell CliShell;

/**
 * @brief CLI shell configuration flags
 */
typedef enum {
    CliShellFlagNone = 0,
    /**
      * @brief Disable exiting from the shell.
      * Commands like `exit` or `Ctrl+D` are ignored with an error message.
      * Useful for UART shells or other interfaces where exiting a shell
      * would lead to the interface becoming unusable until a reset.
      */
    CliShellFlagNonExitable = (1UL << 0),
} CliShellFlag;

/**
 * @brief Called from the shell thread when it is started.
 * 
 * Useful for printing the Message of the Day, or installing platform-specific
 * checks, etc.
 * 
 * @param [in] shell Shell instance
 * @param [in] initial_context As provided to `cli_shell_alloc`
 * 
 * @return Any value that will be passed verbatim to the subsequent callbacks
 */
typedef void* (*CliShellSetup)(CliShell* shell, void* initial_context);

/**
 * @brief Called from the shell thread when it is beginning to stop.
 * 
 * Useful for tearing down anything installed in `CliShellSetup`.
 * 
 * @param [in] context As returned from `CliShellSetup`
 */
typedef void (*CliShellTeardown)(void* context);

/**
 * @brief Called from the shell thread before executing a command.
 * 
 * Useful for filtering commands, or conducting platform-specific checks, etc.
 * 
 * @param [in] context As returned from `CliShellSetup`
 * @param [in] command Full command string, including arguments
 * @param [in] flags Command flags, as provided to `cli_registry_add_command`
 *                   when it was registered. Includes user-defined flags.
 * 
 * @return If `NULL`, the command is permitted to run. Otherwise, the command
 *         does not get ran and this message gets shown to the user.
 */
typedef const char* (*CliShellCmdSetup)(void* context, const char* command, CliCommandFlag flags);

/**
 * @brief Called from the shell thread after a command completes
 * 
 * Useful for tearing down anything installed in `CmdSetup`, etc.
 * 
 * @param [in] context As returned from `CliShellSetup`
 */
typedef void (*CliShellCmdTeardown)(void* context);

typedef struct {
    CliShellFlag flags;

    CliShellSetup setup;
    CliShellTeardown teardown;
    CliShellCmdSetup cmd_setup;
    CliShellCmdTeardown cmd_teardown;

    const char* prompt; //<! The text before the prompt (`>:`)
} CliShellConfig;

/**
 * @brief Returns the Event loop that the shell runs on.
 *
 * @warning Can only be called from inside the shell thread. Intended for use by
 *          the `CliShellX` family of callbacks.
 *
 * @param [in] shell Shell instance
 * 
 * @return Event loop instance
 */
FuriEventLoop* cli_shell_get_event_loop(CliShell* shell);

/**
 * @brief Adds a registry to the shell.
 * 
 * @warning Can only be called from inside the shell thread. Intended for use by
 *          the `CliShellSetup` callback.
 * 
 * @warning This function can be called at most `CLI_SHELL_REGISTRY_CNT` times
 *          for each shell.
 */
void cli_shell_add_registry(CliShell* shell, CliRegistry* registry);

// ======================================
// API for instantiating and using shells
// ======================================

/**
 * @brief Allocates a shell
 * 
 * @param [in] config Static configuration of the shell. Required to live until
 *                    `cli_shell_free`.
 * @param [in] context Passed verbatim to `config->setup` upon setup
 * @param [inout] pipe Input-output pipe to attach the shell to
 * 
 * @return Shell instance
 */
CliShell* cli_shell_alloc(const CliShellConfig* config, void* context, PipeSide* pipe);

/**
 * @brief Frees a shell
 * 
 * @param [in] shell Shell instance
 */
void cli_shell_free(CliShell* shell);

/**
 * @brief Starts a shell
 * 
 * The shell runs in a separate thread. This call is non-blocking.
 * 
 * @param [in] shell Shell instance
 */
void cli_shell_start(CliShell* shell);

/**
 * @brief Joins the shell thread
 * 
 * @warning This call is blocking.
 * 
 * @param [in] shell Shell instance
 */
void cli_shell_join(CliShell* shell);

/**
 * @brief Frees the pipe provided in `cli_shell_alloc` when the shell exits.
 * 
 * @param [in] shell Shell instance
 */
void cli_shell_free_pipe_on_exit(CliShell* shell);

/**
 * @brief Prints a notification while a command is not running
 * 
 * @param [in] shell Shell instance
 * @param [inout] string String to print
 */
void cli_shell_notification_print(CliShell* shell, FuriString* string);

#ifdef __cplusplus
}
#endif
