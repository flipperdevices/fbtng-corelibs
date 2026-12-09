/**
 * @file cli_command_min.h
 * Bare minimum for internal CLI commands including redundant opaque types
 * defined elsewhere. This file is needed for `applications.h`.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CliCommandFlagDefault = 0, /**< Default */
    CliCommandFlagDontAttachStdio = (1 << 1), /**< Do no attach I/O pipe to thread stdio */
    CliCommandFlagUseShellThread =
        (1
         << 2), /**< Don't start a separate thread to run the command in. Incompatible with DontAttachStdio */
    CliCommandFlagExclusive =
        (1 << 3), /**< Only one instance of the command can be run at a time */

    CliCommandFlagShellInternal = (1 << 4), /**< Do not set this flag yourself. Command is defined internally by the shell. */

    CliCommandFlagUser = (1 << 5), /**< Start of user flags range. Never used by the CLI system itself, but passed verbatim to various external callbacks */
} CliCommandFlag;

typedef struct PipeSide PipeSide;
typedef struct FuriString FuriString;

/** 
 * @brief CLI command execution callback pointer
 * 
 * This callback will be called from a separate thread spawned just for your
 * command. The pipe will be installed as the thread's stdio, so you can use
 * `printf`, `getchar` and other standard functions to communicate with the
 * user.
 * 
 * @param [in] pipe     Pipe that can be used to send and receive data. If
 *                      `CliCommandFlagDontAttachStdio` was not set, you can
 *                      also use standard C functions (printf, getc, etc.) to
 *                      access this pipe.
 * @param [in] args     String with what was passed after the command
 * @param [in] context  Whatever you provided to `cli_add_command`
 */
typedef void (*CliCommandExecuteCallback)(PipeSide* pipe, FuriString* args, void* context);

#ifdef __cplusplus
}
#endif
