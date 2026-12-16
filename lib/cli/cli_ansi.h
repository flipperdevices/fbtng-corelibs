#pragma once

#include <furi.h>
#include <containers/pipe.h>

#ifdef __cplusplus
extern "C" {
#endif

// ==============
// Output helpers
// ==============

// text styling

#define ANSI_RESET  "\e[0m"
#define ANSI_BOLD   "\e[1m"
#define ANSI_FAINT  "\e[2m"
#define ANSI_INVERT "\e[7m"

#define ANSI_FG_BLACK      "\e[30m"
#define ANSI_FG_RED        "\e[31m"
#define ANSI_FG_GREEN      "\e[32m"
#define ANSI_FG_YELLOW     "\e[33m"
#define ANSI_FG_BLUE       "\e[34m"
#define ANSI_FG_MAGENTA    "\e[35m"
#define ANSI_FG_CYAN       "\e[36m"
#define ANSI_FG_WHITE      "\e[37m"
#define ANSI_FG_BR_BLACK   "\e[90m"
#define ANSI_FG_BR_RED     "\e[91m"
#define ANSI_FG_BR_GREEN   "\e[92m"
#define ANSI_FG_BR_YELLOW  "\e[93m"
#define ANSI_FG_BR_BLUE    "\e[94m"
#define ANSI_FG_BR_MAGENTA "\e[95m"
#define ANSI_FG_BR_CYAN    "\e[96m"
#define ANSI_FG_BR_WHITE   "\e[97m"

#define ANSI_BG_BLACK      "\e[40m"
#define ANSI_BG_RED        "\e[41m"
#define ANSI_BG_GREEN      "\e[42m"
#define ANSI_BG_YELLOW     "\e[43m"
#define ANSI_BG_BLUE       "\e[44m"
#define ANSI_BG_MAGENTA    "\e[45m"
#define ANSI_BG_CYAN       "\e[46m"
#define ANSI_BG_WHITE      "\e[47m"
#define ANSI_BG_BR_BLACK   "\e[100m"
#define ANSI_BG_BR_RED     "\e[101m"
#define ANSI_BG_BR_GREEN   "\e[102m"
#define ANSI_BG_BR_YELLOW  "\e[103m"
#define ANSI_BG_BR_BLUE    "\e[104m"
#define ANSI_BG_BR_MAGENTA "\e[105m"
#define ANSI_BG_BR_CYAN    "\e[106m"
#define ANSI_BG_BR_WHITE   "\e[107m"

#define ANSI_FLIPPER_BRAND_ORANGE "\e[38;2;255;130;0m"

// cursor positioning

#define ANSI_CURSOR_UP_BY(rows)                    "\e[" rows "A"
#define ANSI_CURSOR_DOWN_BY(rows)                  "\e[" rows "B"
#define ANSI_CURSOR_RIGHT_BY(cols)                 "\e[" cols "C"
#define ANSI_CURSOR_LEFT_BY(cols)                  "\e[" cols "D"
#define ANSI_CURSOR_DOWN_BY_AND_FIRST_COLUMN(rows) "\e[" rows "E"
#define ANSI_CURSOR_UP_BY_AND_FIRST_COLUMN(rows)   "\e[" rows "F"
#define ANSI_CURSOR_HOR_POS(pos)                   "\e[" pos "G"
#define ANSI_CURSOR_POS(row, col)                  "\e[" row ";" col "H"

// erasing

#define ANSI_ERASE_FROM_CURSOR_TO_END   "0"
#define ANSI_ERASE_FROM_START_TO_CURSOR "1"
#define ANSI_ERASE_ENTIRE               "2"

#define ANSI_ERASE_DISPLAY(portion)  "\e[" portion "J"
#define ANSI_ERASE_LINE(portion)     "\e[" portion "K"
#define ANSI_ERASE_SCROLLBACK_BUFFER ANSI_ERASE_DISPLAY("3")

// misc

#define ANSI_INSERT_MODE_ENABLE  "\e[4h"
#define ANSI_INSERT_MODE_DISABLE "\e[4l"
#define ANSI_CURSOR_HIDE         "\e[?25l"
#define ANSI_CURSOR_SHOW         "\e[?25h"

// =============
// Input helpers
// =============

typedef enum FURI_PACKED {
    // ASCII control codes (mapped 1:1)

    CliKeySOH = 0x01, // Start of Heading (Ctrl+A)
    CliKeySTX = 0x02, // Start of Text (Ctrl+B)
    CliKeyETX = 0x03, // End of Text (Ctrl+C)
    CliKeyEOT = 0x04, // End of Transmission (Ctrl+D)
    CliKeyENQ = 0x05, // Enquiry (Ctrl+E)
    CliKeyACK = 0x06, // Acknowledge (Ctrl+F)
    CliKeyBell = 0x07, // BEL, Bell (Ctrl+G)
    CliKeyBackspace = 0x08, // BS, Backspace (Ctrl+H)
    CliKeyTab = 0x09, // HT, Horizontal Tab (Ctrl+I)
    CliKeyLF = 0x0A, // Line Feed (Ctrl+J)
    CliKeyVT = 0x0B, // Vertical Tab (Ctrl+K)
    CliKeyFF = 0x0C, // Form Feed (Ctrl+L)
    CliKeyCR = 0x0D, // Carriage Return (Ctrl+M)
    CliKeySO = 0x0E, // Shift Out (Ctrl+N)
    CliKeySI = 0x0F, // Shift In (Ctrl+O)
    CliKeyDLE = 0x10, // Data Link Escape (Ctrl+P)
    CliKeyDC1_XON = 0x11, // Device control 1 (Ctrl+Q)
    CliKeyDC2 = 0x12, // Device control 2 (Ctrl+R)
    CliKeyDC3_XOFF = 0x13, // Device control 3 (Ctrl+S)
    CliKeyDC4 = 0x14, // Device control 4 (Ctrl+T)
    CliKeyNAK = 0x15, // Negative Acknowledge (Ctrl+U)
    CliKeySYN = 0x16, // Synchronous Idle (Ctrl+V)
    CliKeyETB = 0x17, // End of Transmission Block (Ctrl+W or Ctrl+Backspace)
    CliKeyCAN = 0x18, // Cancel (Ctrl+X)
    CliKeyEM = 0x19, // End of Medium (Ctrl+Y)
    CliKeySUB = 0x1A, // Substitute (Ctrl+Z)
    CliKeyEsc = 0x1B, // Escape
    CliKeyFS = 0x1C, // File Separator
    CliKeyGS = 0x1D, // Group Separator (Ctrl+])
    CliKeyRS = 0x1E, // Record Separator
    CliKeyUS = 0x1F, // Unit Separator (Ctrl+/)

    // ASCII printable characters (mapped 1:1)

    CliKeySpace = 0x20,
    CliKeyPrintableMIN = 0x20,
    CliKeyPrintableMAX = 0x7E,

    // Our private definitions

    CliKeySpecialMIN = 0x80,
    CliKeyUp = CliKeySpecialMIN,
    CliKeyDown = 0x81,
    CliKeyRight = 0x82,
    CliKeyLeft = 0x83,
    CliKeyHome = 0x85,
    CliKeyEnd = 0x87,
    CliKeyInsert,
    CliKeyPageUp,
    CliKeyPageDown,
    CliKeyDelete,
    CliKeyF0,
    CliKeyF1,
    CliKeyF2,
    CliKeyF3,
    CliKeyF4,
    CliKeyF5,
    CliKeyF6,
    CliKeyF7,
    CliKeyF8,
    CliKeyF9,
    CliKeyF10,
    CliKeyF11,
    CliKeyF12,
    CliKeyF13,
    CliKeyF14,
    CliKeyF15,
    CliKeyF16,
    CliKeyF17,
    CliKeyF18,
    CliKeyF19,
    CliKeyF20,

    CliKeyMAX
} CliKey;
static_assert(sizeof(CliKey) == sizeof(char));

typedef enum {
    CliModKeyNo = 0,
    CliModKeyShift = 1,
    CliModKeyAlt = 2,
    CliModKeyCtrl = 4,
    CliModKeyMeta = 8,
} CliModKey;

typedef struct {
    CliModKey modifiers;
    CliKey key;
} CliKeyCombo;

typedef struct CliAnsiParser CliAnsiParser;

/**
 * @brief Allocates an ANSI parser
 */
CliAnsiParser* cli_ansi_parser_alloc(void);

/**
 * @brief Frees an ANSI parser
 */
void cli_ansi_parser_free(CliAnsiParser* parser);

/**
 * @brief Feeds an ANSI parser a character
 * 
 * @warning You must call `_query` immediately after this function
 */
void cli_ansi_parser_feed_character(CliAnsiParser* parser, char c);

/**
 * @brief Feeds an ANSI parser a timeout event
 * 
 * As a user of the ANSI parser API, you are responsible for calling this
 * function some time after the last character was fed into the parser. The
 * recommended timeout is about 10 ms. The exact value does not matter as long
 * as it is small enough for the user not notice a delay, but big enough that
 * when a terminal is sending an escape sequence, this function does not get
 * called in between the characters of the sequence.
 * 
 * @warning You must call `_query` immediately after this function
 */
void cli_ansi_parser_feed_timeout(CliAnsiParser* parser);

/**
 * @brief Returns the key combination parsed by the parser
 * 
 * @warning You must call this function immediately after `_feed_X`
 * 
 * @return `true` if `combo` was populated, `false` if the escape sequence is
 *         not complete yet
 */
bool cli_ansi_parser_query(CliAnsiParser* parser, CliKeyCombo* combo);

/**
 * @brief Formats the key combination as a string
 */
void cli_ansi_parser_format_combo(FuriString* string, CliKeyCombo combo);

// ============================
// Input helpers (managed mode)
// ============================

typedef void (*CliAnsiParserManagedCallback)(CliKeyCombo combo, void* context);

void cli_ansi_parser_managed_attach(CliAnsiParser* parser, FuriEventLoop* event_loop, PipeSide* pipe, CliAnsiParserManagedCallback callback, void* context);

void cli_ansi_parser_managed_detach(CliAnsiParser* parser);

#ifdef __cplusplus
}
#endif
