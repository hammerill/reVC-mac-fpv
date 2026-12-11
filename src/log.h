#pragma once

// Appends a timestamped line to the mod's log: libfpv-reVC.log in
// Contents/Resources/libfpv on macOS (echoed to stderr), libfpv-VC.log in the
// mod's folder on Windows. Thread-safe: libfpv logs from its own threads too.
#if defined(_WIN32)
void Log(const char *fmt, ...) __attribute__((format(gnu_printf, 1, 2)));
#else
void Log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#endif
