// A shared library with a device's file name that is no device.
extern "C"
#if defined(_WIN32)
    __declspec(dllexport)
#else
    __attribute__((visibility("default")))
#endif
int somethingElse() { return 1; }
