#ifndef INSTRUMENTATION_H
#define INSTRUMENTATION_H

#ifdef __cplusplus
extern "C" {
#endif

// Initialize the profiler/logging system (call once in main).
void instr_init(const char *event_log_filename, const char *path_profile_filename);

// Shutdown (flush + close files) (call once before program ends).
void instr_shutdown();

// Call at function entry
void instr_enter(const char *func_name);

// Call at function exit
void instr_exit(const char *func_name);

/*
  Simple macros so you don’t forget to add enter/exit.
  Use them at the start/end of each function.
*/
#define INSTR_ENTER() instr_enter(__func__)
#define INSTR_EXIT()  instr_exit(__func__)

#ifdef __cplusplus
}
#endif

#endif
