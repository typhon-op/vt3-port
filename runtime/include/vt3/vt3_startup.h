/*
 * Start-up trace: a temporary diagnostic for the white-screen / no-audio report.
 *
 * Every milestone of a launch is appended to <data root>/VT3_STARTUP_DIAGNOSTICS.txt as it happens,
 * in plain text, with the phone's wall-clock time and the milliseconds since the trace opened:
 *
 *   2026-12-03 12:34:56.789  +1234ms  vulkan  ok: loader API 1.1.0; requesting Vulkan 1.0
 *   2026-12-03 12:34:56.812  +1257ms  vulkan  FAILED (5): vkCreateSwapchainKHR (VkResult -9)
 *
 * The file is written with write(2) on an append-only descriptor and no stdio buffering, so a
 * launch that hangs, crashes or is killed still leaves every milestone it reached. The app's own
 * Diagnostics screen shows the file, so no PC, ADB or root is needed to read it.
 *
 * The trace is on in this build. VT3_NO_STARTUP_TRACE=1 (in the environment or in vt3.env) turns it
 * off; the variable is read once, when the game library is loaded.
 */
#ifndef VT3_STARTUP_H
#define VT3_STARTUP_H

/* Opens (or creates) <dir>/VT3_STARTUP_DIAGNOSTICS.txt. Idempotent: later calls do nothing. */
void vt3_startup_open(const char *dir);

/* The file being written, or "" when the trace is off or could not be opened. */
const char *vt3_startup_path(void);

/* Appends "<stage> ok: <detail>". Safe from any thread and any time, including before open. */
void vt3_startup_mark(const char *stage, const char *fmt, ...);

/* Appends "<stage> FAILED (<code>): <detail>" and flushes: a failure is the line worth keeping. */
void vt3_startup_fail(const char *stage, int code, const char *fmt, ...);

/* Like vt3_startup_mark, but only the first call for that stage writes (first callback, first
 * presented frame). */
void vt3_startup_once(const char *stage, const char *fmt, ...);

/* fsync(2) the trace, so a line survives the phone being power-cycled right after it. */
void vt3_startup_flush(void);

#endif /* VT3_STARTUP_H */
