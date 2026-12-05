#ifndef _STDARG_H
#define _STDARG_H
typedef char* va_list;
#define va_start(ap, last) ((ap) = (char*)&(last) + 4)
#define va_arg(ap, type)   (*(type*)(((ap) += 4) - 4))
#define va_end(ap)         ((ap) = (char*)0)
#endif
