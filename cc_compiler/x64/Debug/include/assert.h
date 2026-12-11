#ifndef _ASSERT_DECLARED
#define _ASSERT_DECLARED
void _assert(const char* expr, const char* file, unsigned int line);
#endif

#undef assert
#ifdef NDEBUG
#define assert(expr) ((void)0)
#else
#define assert(expr) ((expr) ? (void)0 : _assert(#expr, __FILE__, __LINE__))
#endif
