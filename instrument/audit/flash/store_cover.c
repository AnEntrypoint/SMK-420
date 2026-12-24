void (*cover_hook)(void);
void __sanitizer_cov_trace_pc(void);
void __sanitizer_cov_trace_pc(void)
{
    void (*hook)(void) = cover_hook;
    if (!hook) return;
    cover_hook = 0;
    hook();
    cover_hook = hook;
}
