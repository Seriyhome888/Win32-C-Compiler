#ifndef _STDARG_H
#define _STDARG_H

typedef char* va_list;

#define _VA_ALIGN(t)       ((sizeof(t) + 3) & ~3)
#define va_start(ap, last) ((ap) = (char*)&(last) + _VA_ALIGN(last))
#define va_arg(ap, type)   (*(type*)(((ap) += _VA_ALIGN(type)) - _VA_ALIGN(type)))
#define va_end(ap)         ((ap) = (char*)0)

#endif
