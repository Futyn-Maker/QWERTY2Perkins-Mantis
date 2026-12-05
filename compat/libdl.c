/* Link-time stand-in for the reader's libdl.so.2, where glibc 2.26 keeps dlsym at
 * GLIBC_2.4. Newer toolchains define dlsym in libc instead. Never installed. */
void dlsym(void)
{
    __builtin_trap();
}
