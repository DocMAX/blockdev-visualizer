#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/fs.h>
#include <getopt.h>
#include <sys/select.h>
#include <time.h>

void load_data(int fd, long long total_lbas, int rows, int cols, long long lbas_per_cell, char *data) {
    int total_cells = (rows - 1) * cols;
    for (int i = 0; i < total_cells; i++) {
        int y = i / cols;
        int x = i % cols;
        long long start_lba = (y * cols + x) * lbas_per_cell;
        if (start_lba >= total_lbas) {
            data[i] = ' ';
            continue;
        }
        if (lseek(fd, start_lba * 512, SEEK_SET) < 0) {
            data[i] = 'E';
            continue;
        }
        char buf[1];
        ssize_t n = read(fd, buf, 1);
        if (n != 1) {
            data[i] = 'E';
            continue;
        }
        data[i] = (buf[0] == 0) ? '.' : '#';
        mvprintw(rows - 1, 0, "Loading... %d%%", (i + 1) * 100 / total_cells);
        refresh();
    }
}

int main(int argc, char *argv[]) {
    int analyze = 0;
    int opt;
    while ((opt = getopt(argc, argv, "a")) != -1) {
        if (opt == 'a') analyze = 1;
    }
    if (optind != argc - 1) {
        printf("Usage: %s [-a] <device>\n", argv[0]);
        return 1;
    }
    char *device = argv[optind];
    int fd = open(device, O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }
    long long size;
    if (ioctl(fd, BLKGETSIZE64, &size) < 0) {
        perror("ioctl");
        close(fd);
        return 1;
    }
    long long total_lbas = size / 512;
    FILE *io_fp = NULL;
    if (analyze) {
        char cmd[256];
        snprintf(cmd, sizeof(cmd), "blktrace -d %s -o - | blkparse -i - -f '%%T %%a %%S %%N %%D %%R\\n'", device);
        io_fp = popen(cmd, "r");
        if (!io_fp) {
            perror("popen");
            close(fd);
            return 1;
        }
    }
    initscr();
    noecho();
    curs_set(0);
    keypad(stdscr, TRUE);
    mousemask(BUTTON1_CLICKED, NULL);
    timeout(100);
    int selected_y = 0, selected_x = 0;
    int prev_rows = 0, prev_cols = 0;
    char *data = NULL;
    time_t *timestamps = NULL;
    while (1) {
        int rows, cols;
        getmaxyx(stdscr, rows, cols);
        int grid_rows = rows - 1;
        if (rows != prev_rows || cols != prev_cols) {
            prev_rows = rows;
            prev_cols = cols;
            free(data);
            free(timestamps);
            data = malloc(grid_rows * cols);
            timestamps = malloc(grid_rows * cols * sizeof(time_t));
            long long lbas_per_cell = total_lbas / (grid_rows * cols);
            if (lbas_per_cell == 0) lbas_per_cell = 1;
            for (int i = 0; i < grid_rows * cols; i++) {
                data[i] = '.';
                timestamps[i] = 0;
            }
            if (!analyze) {
                load_data(fd, total_lbas, rows, cols, lbas_per_cell, data);
            }
        }
        long long lbas_per_cell = total_lbas / (grid_rows * cols);
        if (lbas_per_cell == 0) lbas_per_cell = 1;
        time_t now = time(NULL);
        for (int i = 0; i < grid_rows * cols; i++) {
            if (timestamps[i] && now - timestamps[i] >= 1) {
                data[i] = '.';
                timestamps[i] = 0;
            }
        }
        if (io_fp) {
            char line[256];
            if (fgets(line, sizeof(line), io_fp)) {
                long long timestamp;
                char action;
                long long sector;
                long long num_sectors;
                char device_name[16];
                char rw[4];
                if (sscanf(line, "%lld %c %lld %lld %s %s", &timestamp, &action, &sector, &num_sectors, device_name, rw) == 6) {
                    if ((action == 'C' || action == 'D') && (rw[0] == 'R' || rw[0] == 'W')) {
                        long long lba = sector;
                        long long cell_index = lba / lbas_per_cell;
                        int y = cell_index / cols;
                        int x = cell_index % cols;
                        if (y < grid_rows && x < cols) {
                            data[y * cols + x] = rw[0];
                            timestamps[y * cols + x] = now;
                        }
                    }
                }
            }
        }
        for (int y = 0; y < grid_rows; y++) {
            for (int x = 0; x < cols; x++) {
                char ch = data[y * cols + x];
                if (y == selected_y && x == selected_x) {
                    attron(A_REVERSE);
                    mvaddch(y, x, ch);
                    attroff(A_REVERSE);
                } else {
                    mvaddch(y, x, ch);
                }
            }
        }
        move(rows - 1, 0);
        clrtoeol();
        long long sel_start = (selected_y * cols + selected_x) * lbas_per_cell;
        long long sel_end = sel_start + lbas_per_cell - 1;
        if (sel_start < total_lbas) {
            long long start_gb = sel_start * 512 / (1024LL * 1024 * 1024);
            long long end_gb = (sel_end < total_lbas - 1 ? sel_end : total_lbas - 1) * 512 / (1024LL * 1024 * 1024);
            mvprintw(rows - 1, 0, "LBA range: %lld (%lldGB) - %lld (%lldGB)", sel_start, start_gb, sel_end < total_lbas - 1 ? sel_end : total_lbas - 1, end_gb);
        }
        refresh();
        int ch = getch();
        if (ch == 'q') break;
        if (ch == KEY_MOUSE) {
            MEVENT event;
            if (getmouse(&event) == OK) {
                if (event.bstate & BUTTON1_CLICKED) {
                    if (event.y < grid_rows && event.x < cols) {
                        selected_y = event.y;
                        selected_x = event.x;
                    }
                }
            }
        } else {
            if (ch == KEY_UP && selected_y > 0) selected_y--;
            if (ch == KEY_DOWN && selected_y < grid_rows - 1) selected_y++;
            if (ch == KEY_LEFT && selected_x > 0) selected_x--;
            if (ch == KEY_RIGHT && selected_x < cols - 1) selected_x++;
        }
    }
    free(data);
    free(timestamps);
    if (io_fp) pclose(io_fp);
    endwin();
    close(fd);
    return 0;
}