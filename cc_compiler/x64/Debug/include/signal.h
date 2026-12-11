#ifndef _SIGNAL_H
#define _SIGNAL_H

typedef int sig_atomic_t;
typedef void (*_sig_handler_t)(int sig);

#define SIG_DFL ((_sig_handler_t)0)
#define SIG_ERR ((_sig_handler_t)-1)
#define SIG_IGN ((_sig_handler_t)1)

#define SIGINT   2
#define SIGILL   4
#define SIGFPE   8
#define SIGSEGV  11
#define SIGTERM  15
#define SIGBREAK 21
#define SIGABRT  22

_sig_handler_t signal(int sig, _sig_handler_t func);
int raise(int sig);

#endif
