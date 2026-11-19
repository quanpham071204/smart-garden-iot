#ifndef __ESPNOW_MSG_H__
#define __ESPNOW_MSG_H__

#include <stdint.h>

// Packet sent by node2 to node1 over ESP-NOW (keep identical in both projects).
#define ESPNOW_KIND_LIGHT 0
#define ESPNOW_KIND_MOTION 1

typedef struct __attribute__((packed))
{
    uint8_t id;       // node id (node2 = 2)
    uint8_t kind;     // ESPNOW_KIND_LIGHT or ESPNOW_KIND_MOTION
    uint16_t value;   // light % (0..100) or motion 0/1
    uint32_t counter; // increments on every packet
} espnow_msg_t;

#endif
