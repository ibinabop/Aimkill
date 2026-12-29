#ifndef WINDIVERT_H
#define WINDIVERT_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WINDIVERT_LAYER_NETWORK 0
#define WINDIVERT_FLAG_NO_INSTALL 0x0001
#define MAX_PACKET_SIZE 65535

typedef enum {
    WINDIVERT_DIRECTION_OUTBOUND = 0,
    WINDIVERT_DIRECTION_INBOUND = 1
} WINDIVERT_DIRECTION;

typedef struct {
    UINT64 Timestamp;
    UINT32 IfIdx;
    UINT32 SubIfIdx;
    UINT8  Direction;
    // Simplified address structure for compilation
} WINDIVERT_ADDRESS;

typedef HANDLE (WINAPI *P_WINDIVERT_OPEN)(const char*, int, INT16, UINT64);
typedef BOOL (WINAPI *P_WINDIVERT_RECV)(HANDLE, PVOID, UINT32, UINT32*, WINDIVERT_ADDRESS*);
typedef BOOL (WINAPI *P_WINDIVERT_SEND)(HANDLE, const void*, UINT32, UINT32*, const WINDIVERT_ADDRESS*);
typedef BOOL (WINAPI *P_WINDIVERT_CLOSE)(HANDLE);

#ifdef __cplusplus
}
#endif

#endif
