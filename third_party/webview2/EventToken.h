// xnote shim: WebView2.h includes "EventToken.h" (Windows SDK), which MinGW-w64 does not ship
#ifndef XNOTE_EVENTTOKEN_H
#define XNOTE_EVENTTOKEN_H
typedef struct EventRegistrationToken {
    __int64 value;
} EventRegistrationToken;
#endif
