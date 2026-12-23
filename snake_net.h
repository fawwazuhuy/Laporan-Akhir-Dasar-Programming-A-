#ifndef SNAKE_NET_H
#define SNAKE_NET_H

#include <stdint.h>

#define GAME_WIDTH 40
#define GAME_HEIGHT 20
#define MAX_LEN (GAME_WIDTH * GAME_HEIGHT)
#define MAX_OBS 60
#define DEFAULT_PORT 5050

#define MESSAGE_STATE 1

#define STATUS_WAITING 0
#define STATUS_PLAYING 1
#define STATUS_GAME_OVER 2

#pragma pack(push, 1)
typedef struct {
  uint8_t type;
  uint8_t status;
  uint8_t player;
  uint8_t winner;
  uint32_t score[2];
  uint16_t length[2];
  char board[GAME_HEIGHT][GAME_WIDTH];
} StateMessage;
#pragma pack(pop)

#endif
