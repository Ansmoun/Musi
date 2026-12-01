/* diag.h - startup diagnostics: step log, memory sampler, crash report */
#ifndef MUSI_DIAG_H
#define MUSI_DIAG_H

void diag_init(void);
void diag_step(const char *fmt, ...);
void diag_shutdown(void);

#endif
