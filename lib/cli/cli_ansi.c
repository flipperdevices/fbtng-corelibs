#include "cli_ansi.h"

#include <strint/strint.h>

#define TAG                        "CliAnsi"
#define MAX_SUPPORTED_SEQUENCE_LEN strlen("\e[255;255~")
#define MANAGED_TIMEOUT            furi_ms_to_ticks(10)

// #define CLI_ANSI_DEBUG

struct CliAnsiParser {
    char buffer[16];
    bool is_timed_out;

    PipeSide* pipe;
    FuriEventLoop* event_loop;
    FuriEventLoopTimer* timer;
    CliAnsiParserManagedCallback callback;
    void* cb_context;
};

CliAnsiParser* cli_ansi_parser_alloc(void) {
    CliAnsiParser* parser = malloc(sizeof(CliAnsiParser));
    return parser;
}

void cli_ansi_parser_free(CliAnsiParser* parser) {
    furi_check(parser);
    free(parser);
}

void cli_ansi_parser_feed_character(CliAnsiParser* parser, char c) {
    furi_check(parser);
    furi_check(!parser->is_timed_out); // `_query` must be called after each `_feed_X`

    size_t append_to_index = strlen(parser->buffer);
    furi_check(append_to_index < MAX_SUPPORTED_SEQUENCE_LEN);

    parser->buffer[append_to_index] = c;
}

void cli_ansi_parser_feed_timeout(CliAnsiParser* parser) {
    furi_check(parser);
    parser->is_timed_out = true;
}

typedef enum {
    CliAnsiParserStatusSuccess,
    CliAnsiParserStatusEmpty,
    CliAnsiParserStatusError,
    CliAnsiParserStatusNeedMoreChars,
    CliAnsiParserStatusMAX,
} CliAnsiParserStatus;

static CliKey cli_ansi_parser_sequence_end_mnemonic_parse(char c) {
    switch(c) {
    case 'A': return CliKeyUp;
    case 'B': return CliKeyDown;
    case 'C': return CliKeyRight;
    case 'D': return CliKeyLeft;

    case 'F': return CliKeyEnd;
    case 'H': return CliKeyHome;

    case 'P': return CliKeyF1;
    case 'Q': return CliKeyF2;
    case 'R': return CliKeyF3;
    case 'S': return CliKeyF4;
    }
    return 0;
}

bool cli_ansi_parser_query(CliAnsiParser* parser, CliKeyCombo* combo) {
    furi_check(parser);
    furi_check(combo);

    char* buffer = parser->buffer;
    memset(combo, 0, sizeof(*combo));

    CliAnsiParserStatus status;
    size_t break_line_no = 0;
    #define BREAK(_reason) {                     \
        status = CliAnsiParserStatus ## _reason; \
        break_line_no = __LINE__;                \
        break;                                   \
    }

    do {
        // https://en.wikipedia.org/wiki/ANSI_escape_code#Terminal_input_sequences
        //
        // This logic is very convoluted because everyone does whatever they
        // want without any standardization. Every day another terminal comes
        // along and copies whatever VT and XTerm were doing (already a mess),
        // extends it in some unparsable way and calls it a day.
        //
        // Some matching sequences mean different things when sent by different
        // terminals. Worse still, within one terminal, multiple key
        // combinations may map to the same escape sequence. For reliable
        // detection, we should be querying the terminal type and basing off of
        // that. However, that is too complex and is probably overkill for our
        // application.
        //
        // This logic does its best to parse known VT and XTerm sequences and to
        // cleanly discard unknown sequences. Cleanly discarding an unknown
        // sequence is preferred to misinterpreting it.

        if(!strlen(buffer)) BREAK(Empty);

        char* last_char_ptr = buffer + strlen(buffer) - 1;
        char last_char = *last_char_ptr;

        if(buffer[0] != '\e') {
            static const char blacklist[] = { CliKeyBackspace, CliKeyTab, CliKeyLF, CliKeyCR, '\0' };
            if((buffer[0] <= CliKeySUB) && !strchr(blacklist, buffer[0])) {
                char mnemonic = buffer[0];
                combo->modifiers = CliModKeyCtrl;
                combo->key = mnemonic - CliKeySOH + 'A';
            } else {
                combo->key = buffer[0];
            }
            BREAK(Success);
        }

        if(parser->is_timed_out && (strcmp(buffer, "\e") == 0)) {
            combo->key = CliKeyEsc;
            BREAK(Success);
        }
        if(parser->is_timed_out && (strcmp(buffer, "\e[") == 0)) {
            combo->modifiers = CliModKeyAlt;
            combo->key = '[';
            BREAK(Success);
        }

        bool double_escape = memcmp(buffer, "\e\e", 2) == 0;
        if(double_escape) {
            buffer++;
            combo->modifiers = CliModKeyAlt;
        }

        if(strcmp(buffer, "\e") == 0) BREAK(NeedMoreChars);
        if(strcmp(buffer, "\e[") == 0) BREAK(NeedMoreChars);

        if(memcmp(buffer, "\eO", 2) == 0) {
            if(strlen(buffer) == 2) BREAK(NeedMoreChars);
            if(strlen(buffer) >= 4) BREAK(Error);

            char mnemonic = buffer[2];
            CliKey key = cli_ansi_parser_sequence_end_mnemonic_parse(mnemonic);
            combo->key = key;
            BREAK(Success);
        }

        if(memcmp(buffer, "\e[", 2) != 0) {
            combo->modifiers = CliModKeyAlt;
            combo->key = buffer[1];
            BREAK(Success);
        }

        if(!((last_char >= 0x40) && (last_char <= 0x7e))) BREAK(NeedMoreChars);

        char* next_char_after_number = last_char_ptr;
        char* number_start = &buffer[2];

        if(last_char != '~') {
            // <ESC> '[' <mnemonic>
            // <ESC> '[' <mod> <mnemonic>
            // <ESC> '[' '1' ';' <mod> <mnemonic>
            uint8_t modifiers = 1;
            StrintParseError error = strint_to_uint8(number_start, (const char**)&next_char_after_number, &modifiers, 10);

            if((error != StrintParseNoError) && (error != StrintParseAbsentError)) BREAK(Error);
            if(next_char_after_number != last_char_ptr) {
                if((modifiers == 1) && (*next_char_after_number == ';')) {
                    error = strint_to_uint8(next_char_after_number + 1, (const char**)&next_char_after_number, &modifiers, 10);
                    if(error != StrintParseNoError) BREAK(Error);
                } else {
                    BREAK(Error);
                }
            }
            combo->modifiers |= modifiers - 1;

            char mnemonic = last_char;
            combo->key = cli_ansi_parser_sequence_end_mnemonic_parse(mnemonic);
            if(!combo->key) BREAK(Error);
            BREAK(Success);

        } else {
            // <ESC> '[' <code> '~'
            // <ESC> '[' <code> ';' <mod> '~'
            uint8_t keycode = 0;
            uint8_t modifiers = 1;
            StrintParseError error = strint_to_uint8(number_start, (const char**)&next_char_after_number, &keycode, 10);
            if(error != StrintParseNoError) BREAK(Error);

            if((*next_char_after_number != ';') && (*next_char_after_number != '~')) BREAK(Error);
            number_start = next_char_after_number + 1;

            error = strint_to_uint8(number_start, (const char**)&next_char_after_number, &modifiers, 10);
            if((error != StrintParseNoError) && (error != StrintParseAbsentError)) BREAK(Error);

            if(next_char_after_number != last_char_ptr) BREAK(Error);

            static const char keycode_lut[] = {
                [1] = CliKeyHome,
                [2] = CliKeyInsert,
                [3] = CliKeyDelete,
                [4] = CliKeyEnd,
                [5] = CliKeyPageUp,
                [6] = CliKeyPageDown,
                [7] = CliKeyHome,
                [8] = CliKeyEnd,
                [10] = CliKeyF0,
                [11] = CliKeyF1,
                [12] = CliKeyF2,
                [13] = CliKeyF3,
                [14] = CliKeyF4,
                [15] = CliKeyF5,
                [17] = CliKeyF6,
                [18] = CliKeyF7,
                [19] = CliKeyF8,
                [20] = CliKeyF9,
                [21] = CliKeyF10,
                [23] = CliKeyF11,
                [24] = CliKeyF12,
                [25] = CliKeyF13,
                [26] = CliKeyF14,
                [28] = CliKeyF15,
                [29] = CliKeyF16,
                [31] = CliKeyF17,
                [32] = CliKeyF18,
                [33] = CliKeyF19,
                [34] = CliKeyF20,
            };
            if(keycode >= COUNT_OF(keycode_lut)) BREAK(Error);
            if(keycode_lut[keycode] == 0) BREAK(Error);

            combo->key = keycode_lut[keycode];
            combo->modifiers = modifiers - 1;
            BREAK(Success);
        }
    } while(0);

    #undef BREAK

    if(combo->key == 0x7F) { // ASCII DEL
        combo->key = CliKeyBackspace;
    }

    parser->is_timed_out = false;
    buffer = parser->buffer;

    #ifdef CLI_ANSI_DEBUG
    if(status == CliAnsiParserStatusError) {
        printf("\r\n");
        printf("ANSI parse error, break on line %zu\r\n", break_line_no);
        printf("Buffer:");
        for(size_t i = 0; i < strlen(buffer); i++) {
            printf(" %02x", buffer[i]);
        }
        printf("\r\n\r\n");
    }
    #endif

    bool do_reset_buffer = status != CliAnsiParserStatusNeedMoreChars;
    if(do_reset_buffer) {
        memset(buffer, 0, sizeof(parser->buffer));
    }

    bool success = status == CliAnsiParserStatusSuccess;
    if(!success) memset(combo, 0, sizeof(*combo));
    return success;
}

void cli_ansi_parser_format_combo(FuriString* string, CliKeyCombo combo) {
    furi_check(string);

    furi_string_reset(string);

    if(combo.modifiers & CliModKeyCtrl) {
        furi_string_cat_str(string, "Ctrl + ");
    }
    if(combo.modifiers & CliModKeyShift) {
        furi_string_cat_str(string, "Shift + ");
    }
    if(combo.modifiers & CliModKeyAlt) {
        furi_string_cat_str(string, "Alt + ");
    }
    if(combo.modifiers & CliModKeyMeta) {
        furi_string_cat_str(string, "Meta + ");
    }

    if((combo.key >= CliKeyPrintableMIN) && (combo.key <= CliKeyPrintableMAX)) {
        furi_string_cat_printf(string, "'%c'", combo.key);

    } else if(combo.key >= CliKeySpecialMIN) {
        static const char* const key_lut[] = {
            [CliKeyUp - CliKeySpecialMIN] = "Up",
            [CliKeyDown - CliKeySpecialMIN] = "Down",
            [CliKeyRight - CliKeySpecialMIN] = "Right",
            [CliKeyLeft - CliKeySpecialMIN] = "Left",
            [CliKeyHome - CliKeySpecialMIN] = "Home",
            [CliKeyEnd - CliKeySpecialMIN] = "End",
            [CliKeyInsert - CliKeySpecialMIN] = "Insert",
            [CliKeyPageUp - CliKeySpecialMIN] = "PageUp",
            [CliKeyPageDown - CliKeySpecialMIN] = "PageDown",
            [CliKeyDelete - CliKeySpecialMIN] = "Delete",
            [CliKeyF0 - CliKeySpecialMIN] = "F0",
            [CliKeyF1 - CliKeySpecialMIN] = "F1",
            [CliKeyF2 - CliKeySpecialMIN] = "F2",
            [CliKeyF3 - CliKeySpecialMIN] = "F3",
            [CliKeyF4 - CliKeySpecialMIN] = "F4",
            [CliKeyF5 - CliKeySpecialMIN] = "F5",
            [CliKeyF6 - CliKeySpecialMIN] = "F6",
            [CliKeyF7 - CliKeySpecialMIN] = "F7",
            [CliKeyF8 - CliKeySpecialMIN] = "F8",
            [CliKeyF9 - CliKeySpecialMIN] = "F9",
            [CliKeyF10 - CliKeySpecialMIN] = "F10",
            [CliKeyF11 - CliKeySpecialMIN] = "F11",
            [CliKeyF12 - CliKeySpecialMIN] = "F12",
            [CliKeyF13 - CliKeySpecialMIN] = "F13",
            [CliKeyF14 - CliKeySpecialMIN] = "F14",
            [CliKeyF15 - CliKeySpecialMIN] = "F15",
            [CliKeyF16 - CliKeySpecialMIN] = "F16",
            [CliKeyF17 - CliKeySpecialMIN] = "F17",
            [CliKeyF18 - CliKeySpecialMIN] = "F18",
            [CliKeyF19 - CliKeySpecialMIN] = "F19",
            [CliKeyF20 - CliKeySpecialMIN] = "F20",
        };
        if(combo.key > CliKeyF20) {
            furi_string_cat_str(string, "<unknown>");
            return;
        }
        const char* key_name = key_lut[combo.key - CliKeySpecialMIN];
        if(!key_name) {
            furi_string_cat_str(string, "<unknown>");
            return;
        }
        furi_string_cat_str(string, key_name);
        return;

    } else {
        furi_string_cat_printf(string, "0x%02x", combo.key);
    }
}

// ================
// Managed mode API
// ================

static void cli_ansi_parser_managed_query_all(CliAnsiParser* parser) {
    CliKeyCombo combo;
    while(cli_ansi_parser_query(parser, &combo)) {
        parser->callback(combo, parser->cb_context);
    }
}

static void cli_ansi_parser_managed_data_arrived(PipeSide* pipe, void* context) {
    furi_check(pipe);

    CliAnsiParser* parser = context;
    furi_check(parser);
    
    while(pipe_bytes_available(pipe)) {
        char c;
        furi_check(pipe_receive(pipe, &c, 1) == 1);
        cli_ansi_parser_feed_character(parser, c);
        furi_event_loop_timer_start(parser->timer, MANAGED_TIMEOUT);

        cli_ansi_parser_managed_query_all(parser);
    }
}

static void cli_ansi_parser_managed_timer_expired(void* context) {
    CliAnsiParser* parser = context;
    furi_check(parser);
    
    cli_ansi_parser_feed_timeout(parser);
    cli_ansi_parser_managed_query_all(parser);
}

void cli_ansi_parser_managed_attach(CliAnsiParser* parser, FuriEventLoop* event_loop, PipeSide* pipe, CliAnsiParserManagedCallback callback, void* context) {
    furi_check(parser);
    furi_check(event_loop);
    furi_check(pipe);
    furi_check(callback);

    furi_check(!parser->event_loop);
    furi_assert(!parser->timer);
    furi_check(!parser->callback);
    furi_assert(!parser->cb_context);
    furi_assert(!parser->pipe);

    parser->pipe = pipe;
    parser->callback = callback;
    parser->cb_context = context;

    pipe_attach_to_event_loop(pipe, event_loop);
    pipe_set_callback_context(pipe, parser);
    pipe_set_data_arrived_callback(pipe, cli_ansi_parser_managed_data_arrived, 0);

    parser->timer = furi_event_loop_timer_alloc(event_loop, cli_ansi_parser_managed_timer_expired, FuriTimerTypeOnce, parser);
}

void cli_ansi_parser_managed_detach(CliAnsiParser* parser) {
    furi_check(parser);

    furi_event_loop_timer_free(parser->timer);
    pipe_detach_from_event_loop(parser->pipe);

    parser->event_loop = NULL;
    parser->timer = NULL;
    parser->callback = NULL;
    parser->cb_context = NULL;
    parser->pipe = NULL;
}
