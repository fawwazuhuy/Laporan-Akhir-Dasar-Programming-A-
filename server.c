#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "snake_net.h"

#define TICK_MS 120

typedef struct {
  int y;
  int x;
} Point;

typedef struct {
  Point body[MAX_LEN];
  int length;
  int direction;
  int score;
} Snake;

typedef struct {
  Snake snakes[2];
  Point obstacles[MAX_OBS];
  int obstacleCount;
  Point fruit;
  Point goldenFruit;
  int goldenActive;
  int goldenTicks;
  int status;
  int winner;
  int obstacleLevel;
} Game;

static const int directionY[4] = { -1, 1, 0, 0 };
static const int directionX[4] = { 0, 0, -1, 1 };

static int isOpposite(int first, int second) {
  return (first == 0 && second == 1) ||
         (first == 1 && second == 0) ||
         (first == 2 && second == 3) ||
         (first == 3 && second == 2);
}

static int positionUsed(const Game *game, Point point) {
  for (int player = 0; player < 2; player++) {
    for (int i = 0; i < game->snakes[player].length; i++) {
      if (game->snakes[player].body[i].y == point.y &&
          game->snakes[player].body[i].x == point.x) return 1;
    }
  }
  for (int i = 0; i < game->obstacleCount; i++) {
    if (game->obstacles[i].y == point.y &&
        game->obstacles[i].x == point.x) return 1;
  }
  if (game->fruit.y == point.y && game->fruit.x == point.x) return 1;
  return game->goldenActive &&
         game->goldenFruit.y == point.y &&
         game->goldenFruit.x == point.x;
}

static int spawnEmpty(Game *game, Point *point) {
  Point empty[GAME_WIDTH * GAME_HEIGHT];
  int count = 0;

  for (int y = 1; y < GAME_HEIGHT - 1; y++) {
    for (int x = 1; x < GAME_WIDTH - 1; x++) {
      Point candidate = { y, x };
      if (!positionUsed(game, candidate)) empty[count++] = candidate;
    }
  }

  if (count == 0) return 0;
  *point = empty[rand() % count];
  return 1;
}

static void addObstacle(Game *game) {
  Point point;
  if (game->obstacleCount < MAX_OBS && spawnEmpty(game, &point))
    game->obstacles[game->obstacleCount++] = point;
}

static void initializeGame(Game *game) {
  memset(game, 0, sizeof(*game));
  game->status = STATUS_PLAYING;
  for (int player = 0; player < 2; player++) {
    game->snakes[player].length = 3;
    game->snakes[player].direction = player == 0 ? 3 : 2;
    int y = GAME_HEIGHT / 2;
    int headX = player == 0 ? 5 : GAME_WIDTH - 6;
    int step = player == 0 ? -1 : 1;
    for (int i = 0; i < 3; i++) {
      game->snakes[player].body[i].y = y;
      game->snakes[player].body[i].x = headX + i * step;
    }
  }

  for (int i = 0; i < 7; i++) addObstacle(game);
  spawnEmpty(game, &game->fruit);
}

static int hitsObstacle(const Game *game, Point point) {
  if (point.y <= 0 || point.y >= GAME_HEIGHT - 1 ||
      point.x <= 0 || point.x >= GAME_WIDTH - 1) return 1;
  for (int i = 0; i < game->obstacleCount; i++) {
    if (game->obstacles[i].y == point.y &&
        game->obstacles[i].x == point.x) return 1;
  }
  return 0;
}

static Point nextHead(const Snake *snake) {
  Point point = snake->body[0];
  point.y += directionY[snake->direction];
  point.x += directionX[snake->direction];
  return point;
}

static int samePoint(Point first, Point second) {
  return first.y == second.y && first.x == second.x;
}

static int hitsSnake(const Snake *snake, Point point, int tailMoves) {
  int last = snake->length - (tailMoves ? 1 : 0);
  for (int i = 0; i < last; i++) {
    if (samePoint(snake->body[i], point)) return 1;
  }
  return 0;
}

static int delayForGame(const Game *game) {
  int highestScore = game->snakes[0].score > game->snakes[1].score ? game->snakes[0].score : game->snakes[1].score;
  int level = highestScore / 50;
  int delay = TICK_MS - level * 10;
  return delay < 50 ? 50 : delay;
}

static void finishGame(Game *game, int playerOneAlive, int playerTwoAlive) {
  game->status = STATUS_GAME_OVER;
  if (playerOneAlive == playerTwoAlive) game->winner = 0;
  else game->winner = playerOneAlive ? 1 : 2;
}

static void updateGame(Game *game, int turnLocked[2]) {
  Point next[2] = { nextHead(&game->snakes[0]), nextHead(&game->snakes[1]) };
  int eatsFruit[2];
  int eatsGolden[2];
  int alive[2] = { 1, 1 };

  for (int player = 0; player < 2; player++) {
    Snake *snake = &game->snakes[player];
    eatsFruit[player] = samePoint(next[player], game->fruit);
    eatsGolden[player] = game->goldenActive && samePoint(next[player], game->goldenFruit);
    int tailMoves = !eatsFruit[player];

    if (hitsObstacle(game, next[player]) || hitsSnake(snake, next[player], tailMoves)) alive[player] = 0;
    if (hitsSnake(&game->snakes[1 - player], next[player], !eatsFruit[1 - player])) alive[player] = 0;
  }

  if (samePoint(next[0], next[1])) alive[0] = alive[1] = 0;
  if (!alive[0] || !alive[1]) {
    finishGame(game, alive[0], alive[1]);
    return;
  }

  for (int player = 0; player < 2; player++) {
    Snake *snake = &game->snakes[player];
    if (eatsFruit[player] && snake->length < MAX_LEN) snake->length++;
    for (int i = snake->length - 1; i > 0; i--)
      snake->body[i] = snake->body[i - 1];
    snake->body[0] = next[player];

    if (eatsFruit[player]) snake->score += 10;
    if (eatsGolden[player]) {
      snake->score += 50;
      game->goldenActive = 0;
    }
  }

  if (eatsFruit[0] || eatsFruit[1]) {
    spawnEmpty(game, &game->fruit);
    if (!game->goldenActive && rand() % 100 < 20 &&
        spawnEmpty(game, &game->goldenFruit)) {
      game->goldenActive = 1;
      game->goldenTicks = 5000 / delayForGame(game);
    }
  }

  if (game->goldenActive && --game->goldenTicks <= 0)
    game->goldenActive = 0;

  int highestScore = game->snakes[0].score > game->snakes[1].score ? game->snakes[0].score : game->snakes[1].score;
  int level = highestScore / 50;
  while (game->obstacleLevel < level) {
    addObstacle(game);
    game->obstacleLevel++;
  }

  turnLocked[0] = 0;
  turnLocked[1] = 0;
}

static void drawBoard(const Game *game, char board[GAME_HEIGHT][GAME_WIDTH]) {
  memset(board, ' ', GAME_HEIGHT * GAME_WIDTH);
  for (int x = 0; x < GAME_WIDTH; x++) {
    board[0][x] = '-';
    board[GAME_HEIGHT - 1][x] = '-';
  }
  for (int y = 0; y < GAME_HEIGHT; y++) {
    board[y][0] = '|';
    board[y][GAME_WIDTH - 1] = '|';
  }
  board[0][0] = board[0][GAME_WIDTH - 1] = '+';
  board[GAME_HEIGHT - 1][0] = board[GAME_HEIGHT - 1][GAME_WIDTH - 1] = '+';

  for (int i = 0; i < game->obstacleCount; i++)
    board[game->obstacles[i].y][game->obstacles[i].x] = '#';
  board[game->fruit.y][game->fruit.x] = 'X';
  if (game->goldenActive)
    board[game->goldenFruit.y][game->goldenFruit.x] = '$';

  for (int player = 0; player < 2; player++) {
    const Snake *snake = &game->snakes[player];
    char body = player == 0 ? 'o' : '%';
    char head = player == 0 ? 'O' : '@';
    for (int i = snake->length - 1; i >= 1; i--)
      board[snake->body[i].y][snake->body[i].x] = body;
    board[snake->body[0].y][snake->body[0].x] = head;
  }
}

static void makeState(const Game *game, int player, StateMessage *message) {
  memset(message, 0, sizeof(*message));
  message->type = MESSAGE_STATE;
  message->status = (uint8_t)game->status;
  message->player = (uint8_t)(player + 1);
  message->winner = (uint8_t)game->winner;
  message->score[0] = htonl((u_long)game->snakes[0].score);
  message->score[1] = htonl((u_long)game->snakes[1].score);
  message->length[0] = htons((u_short)game->snakes[0].length);
  message->length[1] = htons((u_short)game->snakes[1].length);
  drawBoard(game, message->board);
}

static int sendAll(SOCKET socket, const char *data, int length) {
  int sent = 0;
  while (sent < length) {
    int result = send(socket, data + sent, length - sent, 0);
    if (result == SOCKET_ERROR || result == 0) return 0;
    sent += result;
  }
  return 1;
}

static int sendState(SOCKET clients[2], const Game *game) {
  for (int player = 0; player < 2; player++) {
    StateMessage message;
    makeState(game, player, &message);
    if (!sendAll(clients[player], (const char *)&message, sizeof(message)))
      return 0;
  }
  return 1;
}

static void acceptPlayers(SOCKET listener, SOCKET clients[2], int port) {
  Game waiting = { 0 };
  waiting.status = STATUS_WAITING;
  printf("Menunggu dua pemain pada port %d...\n", port);

  for (int player = 0; player < 2; player++) {
    clients[player] = accept(listener, NULL, NULL);
    if (clients[player] == INVALID_SOCKET) {
      fprintf(stderr, "Gagal menerima client: %d\n", WSAGetLastError());
      exit(1);
    }
    printf("Pemain %d terhubung.\n", player + 1);
    StateMessage message;
    makeState(&waiting, player, &message);
    if (!sendAll(clients[player], (const char *)&message, sizeof(message))) {
      fprintf(stderr, "Gagal mengirim status lobby.\n");
      exit(1);
    }
  }
}

static int runMatch(SOCKET clients[2]) {
  Game game;
  int turnLocked[2] = { 0, 0 };
  int restartRequested[2] = { 0, 0 };
  ULONGLONG lastTick, lastBroadcast;

  initializeGame(&game);
  lastTick = lastBroadcast = GetTickCount64();

  while (1) {
    fd_set readable;
    struct timeval timeout = { 0, 20000 };
    FD_ZERO(&readable);
    FD_SET(clients[0], &readable);
    FD_SET(clients[1], &readable);

    int ready = select(0, &readable, NULL, NULL, &timeout);
    if (ready == SOCKET_ERROR) {
      fprintf(stderr, "Kesalahan select: %d\n", WSAGetLastError());
      return 0;
    }

    for (int player = 0; player < 2; player++) {
      if (!FD_ISSET(clients[player], &readable)) continue;
      char input[32];
      int received = recv(clients[player], input, sizeof(input), 0);
      if (received <= 0) {
        printf("Pemain %d terputus.\n", player + 1);
        return 0;
      }

      for (int i = 0; i < received; i++) {
        char key = input[i];
        if (key == 'Q' || key == 'q') return 0;
        if ((key == 'R' || key == 'r') && game.status == STATUS_GAME_OVER) {
          restartRequested[player] = 1;
          if (restartRequested[0] && restartRequested[1]) {
            initializeGame(&game);
            restartRequested[0] = restartRequested[1] = 0;
            turnLocked[0] = turnLocked[1] = 0;
            lastTick = GetTickCount64();
          }
          continue;
        }

        if (game.status != STATUS_PLAYING || turnLocked[player]) continue;
        int direction = -1;
        if (key == 'w' || key == 'W') direction = 0;
        if (key == 's' || key == 'S') direction = 1;
        if (key == 'a' || key == 'A') direction = 2;
        if (key == 'd' || key == 'D') direction = 3;
        if (direction >= 0 &&
            !isOpposite(direction, game.snakes[player].direction)) {
          game.snakes[player].direction = direction;
          turnLocked[player] = 1;
        }
      }
    }

    ULONGLONG now = GetTickCount64();
    if (game.status == STATUS_PLAYING &&
        now - lastTick >= (ULONGLONG)delayForGame(&game)) {
      updateGame(&game, turnLocked);
      lastTick = now;
    }

    if (now - lastBroadcast >= 50) {
      if (!sendState(clients, &game)) {
        fprintf(stderr, "Client terputus saat mengirim state.\n");
        return 0;
      }
      lastBroadcast = now;
    }
  }
}

int main(int argc, char **argv) {
  WSADATA winsockData;
  SOCKET listener = INVALID_SOCKET;
  SOCKET clients[2] = { INVALID_SOCKET, INVALID_SOCKET };
  struct sockaddr_in address;
  int port = DEFAULT_PORT;

  if (argc > 1) {
    port = atoi(argv[1]);
    if (port < 1 || port > 65535) {
      fprintf(stderr, "Port harus berada di rentang 1 sampai 65535.\n");
      return 1;
    }
  }

  if (WSAStartup(MAKEWORD(2, 2), &winsockData) != 0) {
    fprintf(stderr, "Inisialisasi Winsock gagal.\n");
    return 1;
  }

  listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (listener == INVALID_SOCKET) {
    fprintf(stderr, "Gagal membuat socket: %d\n", WSAGetLastError());
    WSACleanup();
    return 1;
  }

  memset(&address, 0, sizeof(address));
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  address.sin_port = htons((u_short)port);
  if (bind(listener, (struct sockaddr *)&address, sizeof(address)) == SOCKET_ERROR || listen(listener, 2) == SOCKET_ERROR) {
    fprintf(stderr, "Gagal membuka port %d: %d\n", port, WSAGetLastError());
    closesocket(listener);
    WSACleanup();
    return 1;
  }

  srand((unsigned)time(NULL));
  printf("Snake Fruit Rush server aktif. Port: %d\n", port);
  acceptPlayers(listener, clients, port);
  closesocket(listener);

  int result = runMatch(clients);
  closesocket(clients[0]);
  closesocket(clients[1]);
  WSACleanup();
  return result ? 0 : 1;
}
