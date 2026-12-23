#include <windows.h>
#include <mmsystem.h>
#include <stdlib.h>
#include <conio.h>
#include <stdio.h>
#include <string.h>

enum { WIDTH = 384, HEIGHT = 108, FRAME_MS = 100 };
static int source_w = WIDTH, source_h = HEIGHT;
enum { TINTED, LETTERS, MONO };
static int style = TINTED;
static unsigned char rgb[HEIGHT][WIDTH][3];
static const char *styles[] = {"RGB", "Letters", "Mono"};

static int audio(const char *command, char *reply) {
    MCIERROR error = mciSendStringA(command, reply, reply ? 64 : 0, NULL);
    if (!error) return 1;
    char message[256] = {0};
    mciGetErrorStringA(error, message, sizeof message);
    fprintf(stderr, "%s: %s (%lu)\n", command, message, (unsigned long)error);
    return 0;
}

static COORD viewport(HANDLE out) {
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (!GetConsoleScreenBufferInfo(out, &info)) return (COORD){WIDTH, HEIGHT};
    SMALL_RECT r = info.srWindow;
    // Reserve the last column to avoid wrapping and one row for status.
    return (COORD){r.Right - r.Left, r.Bottom - r.Top};
}

static void draw(const char *frame, COORD room, int n, int paused) {
    if (room.X < 1 || room.Y < 1) return;
    int w = min(source_w, min(room.X, room.Y * source_w / source_h));
    int h = max(1, (w * source_h + source_w / 2) / source_w);
    int left = 1 + (room.X - w) / 2, top = 1 + (room.Y - h) / 2;
    // Two true-color attributes and a glyph per cell, plus a cursor move per row.
    static char image[(WIDTH * 42 + 24) * HEIGHT + 1];
    int i = 0;
    int last = -1;
    for (int y = 0; y < h; ++y) {
        i += snprintf(image + i, sizeof image - i, "\033[%d;%dH", top + y, left);
        int row = (2 * y + 1) * source_h / (2 * h);
        for (int x = 0; x < w; ++x) {
            int col = (2 * x + 1) * source_w / (2 * w);
            if (style != MONO) {
                const unsigned char *p = rgb[row][col];
                int r = p[0], g = p[1], b = p[2];
                int color = (r << 16) | (g << 8) | b;
                if (color != last) {
                    if (style == TINTED) {
                        i += snprintf(image + i, sizeof image - i,
                            "\033[38;2;%d;%d;%d;48;2;%d;%d;%dm",
                            min(255, r * 5 / 4), min(255, g * 5 / 4), min(255, b * 5 / 4),
                            r * 4 / 5, g * 4 / 5, b * 4 / 5);
                    } else {
                        i += snprintf(image + i, sizeof image - i, "\033[38;2;%d;%d;%dm", r, g, b);
                    }
                    last = color;
                }
            }
            image[i++] = frame[row * (source_w + 1) + col];
        }
    }
    image[i] = '\0';
    if (style == LETTERS) fputs("\033[40m", stdout);
    fwrite(image, 1, i, stdout);
    printf("\033[0m\033[%d;1H\033[K", room.Y + 1);
    if (paused) printf("%04d | %dx%d | C: %s | Space: resume | Q: quit", n, w, h, styles[style]);
    fflush(stdout);
}

int main(int argc, char **argv) {
    int check = argc == 2 && strcmp(argv[1], "--check") == 0;
    const char *folder = "ascii_hd";
    if (GetFileAttributesA("ascii_hd/0001.txt") == INVALID_FILE_ATTRIBUTES) {
        folder = "ascii";
        source_w = 100;
        source_h = 28;
    }
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (!check) {
        if (!GetConsoleMode(out, &mode) ||
            !SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
            fprintf(stderr, "Run in Windows Terminal.\n");
            return 1;
        }
    }

    FILE *colors = source_w == WIDTH ? fopen("colors.rgb", "rb") : NULL;
    if (!colors) style = MONO;
    char reply[64];
    int sound = !check && !(argc == 2 && strcmp(argv[1], "--mute") == 0);
    if (sound && (!audio("open music.wav type waveaudio alias music", NULL) ||
                  !audio("set music time format milliseconds", NULL))) {
        mciSendStringA("close music", NULL, 0, NULL);
        sound = 0;
        Sleep(1500);
    }
    if (!check) printf("\033[?25l");
    COORD previous = {-1, -1};
    int running = 0, position = 0;
    int n = 1, paused = 0, status = 0;
    ULONGLONG start = 0;
    for (;;) {
        char path[64], frame[(WIDTH + 1) * HEIGHT + 1];
        snprintf(path, sizeof path, "%s/%04d.txt", folder, n);
        FILE *file = fopen(path, "r");
        if (!file) {
            if (n == 1 || errno != ENOENT) {
                perror(path);
                status = 1;
            }
            break;
        }
        size_t len = fread(frame, 1, sizeof frame, file);
        fclose(file);
        int valid = len == (size_t)(source_w + 1) * source_h;
        for (int row = 0; valid && row < source_h; ++row)
            valid = frame[(row + 1) * (source_w + 1) - 1] == '\n';
        if (!valid) {
            fprintf(stderr, "Expected %d x %d: %s\n", source_w, source_h, path);
            status = 1;
            break;
        }
        if (colors && (_fseeki64(colors, (long long)(n - 1) * sizeof rgb, SEEK_SET) ||
                       fread(rgb, 1, sizeof rgb, colors) != sizeof rgb)) {
            fprintf(stderr, "Incomplete colors.rgb at frame %d\n", n);
            status = 1;
            break;
        }
        if (check) {
            ++n;
            continue;
        }
        int redraw = 1;
        for (;;) {
            if (_kbhit()) {
                int key = _getch();
                if (key == 'q' || key == 'Q' || key == 27) goto done;
                if (colors && (key == 'c' || key == 'C')) {
                    style = (style + 1) % 3;
                    redraw = 1;
                }
                if (key == ' ') {
                    paused = !paused;
                    redraw = 1;
                }
            }
            COORD room = viewport(out);
            if (room.X != previous.X || room.Y != previous.Y) {
                printf("\033[2J");
                previous = room;
                redraw = 1;
            }
            int small = room.X < 64 || room.Y < 18;
            int play = !paused && !small;
            if (running != play) {
                if (sound) {
                    char command[64];
                    snprintf(command, sizeof command, "play music from %d", position);
                    if (!audio(play ? command : "stop music", NULL)) {
                        status = 1;
                        goto done;
                    }
                } else if (play) start = GetTickCount64() - position;
                running = play;
            }
            if (small) {
                if (redraw) {
                    printf("\033[HMaximize terminal (need 65x19, now %dx%d). Q: quit",
                           room.X + 1, room.Y + 1);
                    fflush(stdout);
                    redraw = 0;
                }
                Sleep(50);
                continue;
            }
            // Follow the audio clock even when the terminal misses a frame.
            if (running) {
                if (sound) {
                    if (!audio("status music position", reply)) {
                        status = 1;
                        goto done;
                    }
                    position = atoi(reply);
                    if (!audio("status music mode", reply)) {
                        status = 1;
                        goto done;
                    }
                    if (!strcmp(reply, "stopped")) goto done;
                } else position = (int)(GetTickCount64() - start);
                int target = 1 + position / FRAME_MS;
                if (target != n) {
                    n = target;
                    break;
                }
            }
            if (redraw) {
                draw(frame, room, n, paused);
                redraw = 0;
            }
            Sleep(10);
        }
    }
done:
    if (colors) {
        if (check && fgetc(colors) != EOF) {
            fprintf(stderr, "Extra data in colors.rgb\n");
            status = 1;
        }
        fclose(colors);
    }
    if (sound) audio("close music", NULL);
    if (check) printf("Checked %d frames (%d x %d).\n", n - 1, source_w, source_h);
    else {
        puts("\033[0m\033[?25h");
        SetConsoleMode(out, mode);
    }
    return status;
}
