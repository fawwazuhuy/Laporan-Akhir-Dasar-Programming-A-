#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <conio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "snake_net.h"

#define SCREEN_WIDTH (GAME_WIDTH + 2)
#define SCREEN_HEIGHT (GAME_HEIGHT + 5)

#define WHITE (FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE)
#define GREEN (FOREGROUND_GREEN | FOREGROUND_INTENSITY)
#define CYAN (FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY)
#define RED (FOREGROUND_RED | FOREGROUND_INTENSITY)
#define YELLOW (FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY)

static CHAR_INFO screen[SCREEN_WIDTH * SCREEN_HEIGHT];
static HANDLE output;

static void putText(int row, int column, WORD color, const char *text) {
  for (int i = 0; text[i] != '\0'; i++) {
    int x = column + i;
    if (row < 0 || row >= SCREEN_HEIGHT || x < 0 || x >= SCREEN_WIDTH) continue;
    screen[row * SCREEN_WIDTH + x].Char.AsciiChar = text[i];
    screen[row * SCREEN_WIDTH + x].Attributes = color;
  }
}

static void draw(const StateMessage *state, int player) {
  char text[160];
  memset(screen, 0, sizeof(screen));
  for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++)
    screen[i].Attributes = WHITE;

  putText(0, 2, WHITE, "Snake Duel");
  snprintf(text, sizeof(text), "Pemain: %d   Skor: %lu - %lu   Panjang: %u - %u",
           player, (unsigned long)ntohl(state->score[0]),
           (unsigned long)ntohl(state->score[1]),
           (unsigned)ntohs(state->length[0]),
           (unsigned)ntohs(state->length[1]));
  putText(1, 2, WHITE, text);
  putText(2, 2, WHITE, "WASD/Panah: gerak | Q: keluar");

  for (int x = 0; x < SCREEN_WIDTH; x++) {
    screen[3 * SCREEN_WIDTH + x].Char.AsciiChar = '-';
    screen[(SCREEN_HEIGHT - 1) * SCREEN_WIDTH + x].Char.AsciiChar = '-';
  }
  for (int y = 3; y < SCREEN_HEIGHT; y++) {
    screen[y * SCREEN_WIDTH].Char.AsciiChar = '|';
    screen[y * SCREEN_WIDTH + SCREEN_WIDTH - 1].Char.AsciiChar = '|';
  }
  screen[3 * SCREEN_WIDTH].Char.AsciiChar = '+';
  screen[3 * SCREEN_WIDTH + SCREEN_WIDTH - 1].Char.AsciiChar = '+';
  screen[(SCREEN_HEIGHT - 1) * SCREEN_WIDTH].Char.AsciiChar = '+';
  screen[SCREEN_HEIGHT * SCREEN_WIDTH - 1].Char.AsciiChar = '+';

  for (int y = 0; y < GAME_HEIGHT; y++) {
    for (int x = 0; x < GAME_WIDTH; x++) {
      char cell = state->board[y][x];
      int index = (y + 4) * SCREEN_WIDTH + x + 1;
      screen[index].Char.AsciiChar = cell;
      if (cell == 'O' || cell == 'o') screen[index].Attributes = GREEN;
      else if (cell == '@' || cell == '%') screen[index].Attributes = CYAN;
      else if (cell == 'X') screen[index].Attributes = RED;
      else if (cell == '$') screen[index].Attributes = YELLOW;
    }
  }

  if (state->status == STATUS_WAITING) {
    putText(GAME_HEIGHT / 2 + 4, 7, YELLOW, "Menunggu pemain kedua...");
  } else if (state->status == STATUS_GAME_OVER) {
    if (state->winner == 0)
      putText(GAME_HEIGHT / 2 + 4, 16, YELLOW, "HASIL: SERI");
    else {
      snprintf(text, sizeof(text), "Pemain %u menang!", (unsigned)state->winner);
      putText(GAME_HEIGHT / 2 + 4, 14, YELLOW, text);
    }
    putText(GAME_HEIGHT / 2 + 5, 7, WHITE, "Tekan R bersama-sama untuk ulang");
  }

  COORD bufferSize = { SCREEN_WIDTH, SCREEN_HEIGHT };
  COORD bufferOrigin = { 0, 0 };
  SMALL_RECT target = { 0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1 };
  WriteConsoleOutputA(output, screen, bufferSize, bufferOrigin, &target);
}

static int sendInput(SOCKET socket, char key) {
  return send(socket, &key, 1, 0) == 1;
}

static int receiveState(SOCKET socket, StateMessage *state) {
  static char data[sizeof(StateMessage)];
  static int received = 0;
  fd_set readable;
  struct timeval timeout = { 0, 0 };

  FD_ZERO(&readable);
  FD_SET(socket, &readable);
  int ready = select(0, &readable, NULL, NULL, &timeout);
  if (ready == SOCKET_ERROR) return -1;
  if (ready == 0) return 0;

  int count = recv(socket, data + received,(int)sizeof(StateMessage) - received, 0);
  if (count <= 0) return -1;
  received += count;
  if (received < (int)sizeof(StateMessage)) return 0;

  memcpy(state, data, sizeof(*state));
  received = 0;
  return state->type == MESSAGE_STATE ? 1 : -1;
}

static void handleKey(int key, char *action) {
  *action = 0;
  if (key == 0 || key == 224) {
    int arrow = _getch();
    if (arrow == 72) *action = 'w';
    else if (arrow == 80) *action = 's';
    else if (arrow == 75) *action = 'a';
    else if (arrow == 77) *action = 'd';
    return;
  }
  if (key >= 'A' && key <= 'Z') key = key - 'A' + 'a';
  if (key == 'w' || key == 'a' || key == 's' || key == 'd' ||
      key == 'q' || key == 'r') *action = (char)key;
}

int main(int argc, char **argv) {
  WSADATA winsockData;
  SOCKET connection;
  struct addrinfo hints, *serverAddress = NULL;
  const char *host = argc > 1 ? argv[1] : "127.0.0.1";
  char port[8];
  int portNumber = argc > 2 ? atoi(argv[2]) : DEFAULT_PORT;
  StateMessage state;
  int player = 0;
  int connected = 0;
  CONSOLE_SCREEN_BUFFER_INFO consoleInfo;
  CONSOLE_CURSOR_INFO cursorInfo, originalCursor;

  if (portNumber < 1 || portNumber > 65535) {
    fprintf(stderr, "Port harus berada di rentang 1 sampai 65535.\n");
    return 1;
  }
  snprintf(port, sizeof(port), "%d", portNumber);

  if (WSAStartup(MAKEWORD(2, 2), &winsockData) != 0) {
    fprintf(stderr, "Inisialisasi Winsock gagal.\n");
    return 1;
  }

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_protocol = IPPROTO_TCP;
  int lookupResult = getaddrinfo(host, port, &hints, &serverAddress);
  if (lookupResult != 0) {
    fprintf(stderr, "Alamat server tidak valid: %d\n", lookupResult);
    WSACleanup();
    return 1;
  }

  connection = socket(serverAddress->ai_family, serverAddress->ai_socktype,serverAddress->ai_protocol);
  if (connection == INVALID_SOCKET ||
      connect(connection, serverAddress->ai_addr,(int)serverAddress->ai_addrlen) == SOCKET_ERROR) {
    fprintf(stderr, "Tidak dapat terhubung ke %s:%d (error %d).\n",host, portNumber, WSAGetLastError());
    if (connection != INVALID_SOCKET) closesocket(connection);
    freeaddrinfo(serverAddress);
    WSACleanup();
    return 1;
  }
  freeaddrinfo(serverAddress);

  output = GetStdHandle(STD_OUTPUT_HANDLE);
  if (!GetConsoleScreenBufferInfo(output, &consoleInfo)) {
    fprintf(stderr, "Jalankan client dari Windows Terminal atau Command Prompt.\n");
    closesocket(connection);
    WSACleanup();
    return 1;
  }
  int windowWidth = consoleInfo.srWindow.Right - consoleInfo.srWindow.Left + 1;
  int windowHeight = consoleInfo.srWindow.Bottom - consoleInfo.srWindow.Top + 1;
  if (windowWidth < SCREEN_WIDTH || windowHeight < SCREEN_HEIGHT) {
    fprintf(stderr, "Terminal perlu minimal %dx%d; ukuran sekarang %dx%d.\n",
            SCREEN_WIDTH, SCREEN_HEIGHT, windowWidth, windowHeight);
    closesocket(connection);
    WSACleanup();
    return 1;
  }

  if (!GetConsoleCursorInfo(output, &cursorInfo)) {
    fprintf(stderr, "Tidak dapat membaca konfigurasi cursor terminal.\n");
    closesocket(connection);
    WSACleanup();
    return 1;
  }
  originalCursor = cursorInfo;
  cursorInfo.bVisible = FALSE;
  SetConsoleCursorInfo(output, &cursorInfo);

  while (!connected) {
    int result = receiveState(connection, &state);
    if (result < 0) {
      fprintf(stderr, "Koneksi ke server terputus.\n");
      goto cleanup;
    }
    if (result > 0) {
      player = state.player;
      connected = 1;
      draw(&state, player);
    }
    Sleep(10);
  }

  while (1) {
    while (_kbhit()) {
      char action;
      handleKey(_getch(), &action);
      if (action == 'q') {
        sendInput(connection, action);
        goto cleanup;
      }
      if (action != 0 && !sendInput(connection, action)) {
        fprintf(stderr, "Gagal mengirim input ke server.\n");
        goto cleanup;
      }
    }

    int result = receiveState(connection, &state);
    if (result < 0) {
      fprintf(stderr, "Koneksi ke server terputus.\n");
      break;
    }
    if (result > 0) draw(&state, player);
    Sleep(10);
  }

cleanup:
  SetConsoleCursorInfo(output, &originalCursor);
  closesocket(connection);
  WSACleanup();
  return 0;
}
