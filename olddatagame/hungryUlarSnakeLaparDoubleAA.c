#include <windows.h>
#include <conio.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MAX_LEN 5000
#define MAX_OBS 60
#define MIN_Y 15
#define MIN_X 40

#define HIJAU  (FOREGROUND_GREEN | FOREGROUND_INTENSITY)
#define MERAH  (FOREGROUND_RED | FOREGROUND_INTENSITY)
#define KUNING (FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY)
#define PUTIH  (FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE)

typedef struct { int y, x; } Point;

HANDLE hOut;
CHAR_INFO *layar;
SMALL_RECT jendela;
int maxY, maxX;
int areaMaxY, areaMaxX;

Point ular[MAX_LEN];
int panjang;
int arah, arahGerak;

Point buah, buahEmas;
int emasAktif, emasTimer;

Point rintangan[MAX_OBS];
int jumlahRintangan;

int skor, level, delayUs;
int skorTinggi = 0;
int gameOver = 0;
int pause_ = 0;
int keluar = 0;

int posTerpakai(Point p) {
  for (int i = 0; i < panjang; i++)
    if (ular[i].y == p.y && ular[i].x == p.x) return 1;
  for (int i = 0; i < jumlahRintangan; i++)
    if (rintangan[i].y == p.y && rintangan[i].x == p.x) return 1;
  if (buah.y == p.y && buah.x == p.x) return 1;
  if (emasAktif && buahEmas.y == p.y && buahEmas.x == p.x) return 1;
  return 0;
}

Point spawnKosong() {
  Point p;
  do {
    p.y = 1 + rand() % (areaMaxY - 2);
    p.x = 1 + rand() % (areaMaxX - 2);
  } while (posTerpakai(p));
  return p;
}

void spawnBuah() {
  buah.y = -1; buah.x = -1;
  buah = spawnKosong();
}

void tambahRintangan() {
  if (jumlahRintangan >= MAX_OBS) return;
  Point p;
  do {
    p = spawnKosong();
  } while (abs(p.y - ular[0].y) + abs(p.x - ular[0].x) < 5);
  rintangan[jumlahRintangan++] = p;
}

void initGame() {
  panjang = 3;
  arah = 3;
  arahGerak = 3;
  for (int i = 0; i < panjang; i++) {
    ular[i].y = areaMaxY / 2;
    ular[i].x = areaMaxX / 2 - i;
  }

  skor = 0;
  level = 1;
  delayUs = 120000;
  emasAktif = 0;
  jumlahRintangan = 0;
  gameOver = 0;
  pause_ = 0;

  buah.y = -1; buah.x = -1;
  spawnBuah();

  int awal = 5 + rand() % 4;
  for (int i = 0; i < awal; i++) tambahRintangan();
}

void handleInput(int ch) {
  int baru = arah;
  if (ch == 'w') baru = 0;
  if (ch == 's') baru = 1;
  if (ch == 'a') baru = 2;
  if (ch == 'd') baru = 3;
  if (baru != (arahGerak ^ 1)) arah = baru;
}

void bacaInput() {
  while (_kbhit()) {
    int ch = _getch();
    if (ch == 0 || ch == 224) {
      int k = _getch();
      if (k == 72) ch = 'w';
      else if (k == 80) ch = 's';
      else if (k == 75) ch = 'a';
      else if (k == 77) ch = 'd';
      else continue;
    }
    if (ch >= 'A' && ch <= 'Z') ch = ch - 'A' + 'a';

    if (ch == 'q') keluar = 1;
    else if (ch == 'r') { if (gameOver) initGame(); }
    else if (ch == 'p') { if (!gameOver) pause_ = !pause_; }
    else if (!gameOver && !pause_) handleInput(ch);
  }
}

int cekTabrakan(Point p) {
  if (p.y < 1 || p.y > areaMaxY - 2 || p.x < 1 || p.x > areaMaxX - 2) return 1;
  for (int i = 0; i < jumlahRintangan; i++)
    if (rintangan[i].y == p.y && rintangan[i].x == p.x) return 1;
  for (int i = 0; i < panjang - 1; i++)
    if (ular[i].y == p.y && ular[i].x == p.x) return 1;
  return 0;
}

void cekLevel() {
  int levelBaru = skor / 50 + 1;
  while (level < levelBaru) {
    level++;
    delayUs -= 10000;
    if (delayUs < 40000) delayUs = 40000;
    tambahRintangan();
  }
}

void updateUlar() {
  Point next = ular[0];
  switch (arah) {
    case 0: next.y--; break;
    case 1: next.y++; break;
    case 2: next.x--; break;
    case 3: next.x++; break;
  }

  if (cekTabrakan(next)) {
    gameOver = 1;
    if (skor > skorTinggi) skorTinggi = skor;
    return;
  }

  Point ekorLama = ular[panjang - 1];
  for (int i = panjang - 1; i > 0; i--) ular[i] = ular[i - 1];
  ular[0] = next;
  arahGerak = arah;

  if (next.y == buah.y && next.x == buah.x) {
    skor += 10;
    if (panjang < MAX_LEN) ular[panjang++] = ekorLama;
    spawnBuah();

    if (!emasAktif && rand() % 100 < 20) {
      buahEmas = spawnKosong();
      emasAktif = 1;
      emasTimer = 5000000 / delayUs;
    }
    cekLevel();
  }
  else if (emasAktif && next.y == buahEmas.y && next.x == buahEmas.x) {
    skor += 50;
    emasAktif = 0;
    cekLevel();
  }

  if (emasAktif) {
    emasTimer--;
    if (emasTimer <= 0) emasAktif = 0;
  }
}

void bersihLayar() {
  for (int i = 0; i < maxX * maxY; i++) {
    layar[i].Char.AsciiChar = ' ';
    layar[i].Attributes = PUTIH;
  }
}

void tulis(int row, int col, WORD warna, const char *s) {
  for (int i = 0; s[i] != '\0'; i++) {
    int c = col + i;
    if (row < 0 || row >= maxY || c < 0 || c >= maxX) continue;
    layar[row * maxX + c].Char.AsciiChar = s[i];
    layar[row * maxX + c].Attributes = warna;
  }
}

void taruh(int y, int x, char ch, WORD warna) {
  char s[2] = { ch, '\0' };
  tulis(y + 3, x, warna, s);
}

void gambar() {
  char buf[128];

  bersihLayar();

  tulis(0, 2, PUTIH, "Hungry Ular Snake Lapar");
  snprintf(buf, sizeof(buf), "Skor: %d   Level: %d   Panjang: %d   Tertinggi: %d",
           skor, level, panjang, skorTinggi);
  tulis(1, 2, PUTIH, buf);
  tulis(2, 2, PUTIH, "WASD/Panah: gerak | P: jeda | Q: keluar");

  for (int x = 0; x < areaMaxX; x++) {
    taruh(0, x, '-', PUTIH);
    taruh(areaMaxY - 1, x, '-', PUTIH);
  }
  for (int y = 0; y < areaMaxY; y++) {
    taruh(y, 0, '|', PUTIH);
    taruh(y, areaMaxX - 1, '|', PUTIH);
  }
  taruh(0, 0, '+', PUTIH);
  taruh(0, areaMaxX - 1, '+', PUTIH);
  taruh(areaMaxY - 1, 0, '+', PUTIH);
  taruh(areaMaxY - 1, areaMaxX - 1, '+', PUTIH);

  for (int i = 0; i < jumlahRintangan; i++)
    taruh(rintangan[i].y, rintangan[i].x, '#', PUTIH);

  taruh(buah.y, buah.x, 'X', MERAH);

  if (emasAktif) taruh(buahEmas.y, buahEmas.x, '$', KUNING);

  for (int i = panjang - 1; i >= 1; i--)
    taruh(ular[i].y, ular[i].x, 'o', HIJAU);
  taruh(ular[0].y, ular[0].x, 'O', HIJAU);

  if (pause_)
    tulis(3 + areaMaxY / 2, areaMaxX / 2 - 4, PUTIH, "- JEDA -");

  if (gameOver) {
    int cy = 3 + areaMaxY / 2, cx = areaMaxX / 2;
    tulis(cy - 1, cx - 5, PUTIH, "GAME OVER");
    snprintf(buf, sizeof(buf), "Skor akhir: %d", skor);
    tulis(cy, cx - 8, PUTIH, buf);
    tulis(cy + 1, cx - 12, PUTIH, "R: main ulang | Q: keluar");
  }

  COORD ukuran = { (SHORT)maxX, (SHORT)maxY };
  COORD asal = { 0, 0 };
  SMALL_RECT tulisRect = jendela;
  WriteConsoleOutputA(hOut, layar, ukuran, asal, &tulisRect);
}

int main(void)
{
  CONSOLE_SCREEN_BUFFER_INFO info;
  CONSOLE_CURSOR_INFO kursor;

  hOut = GetStdHandle(STD_OUTPUT_HANDLE);
  if (!GetConsoleScreenBufferInfo(hOut, &info)) {
    printf("Jalankan program ini di Terminal ya.\n");
    return 1;
  }

  jendela = info.srWindow;
  maxX = jendela.Right - jendela.Left + 1;
  maxY = jendela.Bottom - jendela.Top + 1;

  if (maxY < MIN_Y || maxX < MIN_X) {
    printf("Terminal kekecilan. Minimal %dx%d, sekarang ukuran %dx%d.\n",
           MIN_X, MIN_Y, maxX, maxY);
    return 1;
  }

  areaMaxY = maxY - 3;
  areaMaxX = maxX;

  layar = (CHAR_INFO *)malloc(sizeof(CHAR_INFO) * maxX * maxY);
  if (layar == NULL) return 1;

  GetConsoleCursorInfo(hOut, &kursor);
  CONSOLE_CURSOR_INFO kursorAsli = kursor;
  kursor.bVisible = FALSE;
  SetConsoleCursorInfo(hOut, &kursor);

  srand((unsigned)time(NULL));
  initGame();

  while (!keluar) {
    bacaInput();
    if (keluar) break;

    if (gameOver) {
      gambar();
      Sleep(50);
      continue;
    }

    if (!pause_) updateUlar();

    gambar();
    Sleep(delayUs / 1000);
  }

  SetConsoleCursorInfo(hOut, &kursorAsli);
  COORD bawah = { 0, (SHORT)(jendela.Bottom) };
  SetConsoleCursorPosition(hOut, bawah);
  SetConsoleTextAttribute(hOut, PUTIH);
  printf("\n");
  free(layar);

  return 0;
}
