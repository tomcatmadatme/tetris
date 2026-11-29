#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#include <time.h>
#include <signal.h>

// 游戏区域宽高（宽度需为奇数，高度自定义）
#define WIDTH 12
#define HEIGHT 20

// 方块形状数量（7种经典俄罗斯方块）
#define SHAPES 7

// 游戏区域二维数组，0为空，非0为方块
int board[HEIGHT][WIDTH];
// 当前下落方块属性
int cur_shape, cur_rot, cur_x, cur_y;
// 游戏结束标志
int game_over = 0;
// 得分
int score = 0;

// 7种方块形状定义 (I, O, T, L, J, S, Z)
// 每种方块4个旋转状态，每个状态4x4网格
const int shapes[SHAPES][4][4][4] = {
    // I 型
    {{{1,1,1,1},{0,0,0,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,0,0},{0,1,0,0},{0,1,0,0}},
     {{1,1,1,1},{0,0,0,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,0,0},{0,1,0,0},{0,1,0,0}}},
    // O 型
    {{{1,1,0,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},{{1,1,0,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},
     {{1,1,0,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},{{1,1,0,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}}},
    // T 型
    {{{1,1,1,0},{0,1,0,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}},
     {{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},{{1,0,0,0},{1,1,0,0},{1,0,0,0},{0,0,0,0}}},
    // L 型
    {{{1,1,1,0},{1,0,0,0},{0,0,0,0},{0,0,0,0}},{{1,1,0,0},{0,1,0,0},{0,1,0,0},{0,0,0,0}},
     {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},{{1,0,0,0},{1,0,0,0},{1,1,0,0},{0,0,0,0}}},
    // J 型
    {{{1,1,1,0},{0,0,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,0,0},{1,1,0,0},{0,0,0,0}},
     {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},{{1,1,0,0},{1,0,0,0},{1,0,0,0},{0,0,0,0}}},
    // S 型
    {{{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},{{1,0,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}},
     {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},{{1,0,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}}},
    // Z 型
    {{{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{1,1,0,0},{1,0,0,0},{0,0,0,0}},
     {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{1,1,0,0},{1,0,0,0},{0,0,0,0}}}
};

// 键盘无回显非阻塞读取（Linux/Unix环境）
int kbhit() {
    struct termios oldt, newt;
    int ch;
    int oldf;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);
    ch = getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    fcntl(STDIN_FILENO, F_SETFL, oldf);
    if (ch != EOF) {
        ungetc(ch, stdin);
        return 1;
    }
    return 0;
}

int getch() {
    struct termios oldt, newt;
    int ch;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    ch = getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    return ch;
}

// 清屏（兼容大部分终端）
void clear_screen() {
    printf("\033[H\033[2J");
    fflush(stdout);
}

// 隐藏光标
void hide_cursor() {
    printf("\033[?25l");
    fflush(stdout);
}

// 显示光标
void show_cursor() {
    printf("\033[?25h");
    fflush(stdout);
}

// 移动光标到指定位置
void gotoxy(int x, int y) {
    printf("\033[%d;%dH", y, x);
    fflush(stdout);
}

// 绘制边框与游戏区域
void draw_board() {
    gotoxy(1, 1);
    printf("=== 俄罗斯方块 === 得分: %d\n", score);
    for (int y = 0; y < HEIGHT; y++) {
        printf("|");
        for (int x = 0; x < WIDTH; x++) {
            if (board[y][x])
                printf("[]"); // 已有方块
            else
                printf("  "); // 空白
        }
        printf("|\n");
    }
    printf("===================\n");
    printf("← → 移动 | ↑ 旋转 | ↓ 加速 | 空格 落底 | Q 退出\n");
}

// 检查碰撞
int check_collision(int shape, int rot, int x, int y) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            if (shapes[shape][rot][i][j]) {
                int nx = x + j;
                int ny = y + i;
                if (nx < 0 || nx >= WIDTH || ny >= HEIGHT)
                    return 1;
                if (ny >= 0 && board[ny][nx])
                    return 1;
            }
        }
    }
    return 0;
}

// 合并方块到面板
void merge_block() {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            if (shapes[cur_shape][cur_rot][i][j]) {
                int nx = cur_x + j;
                int ny = cur_y + i;
                if (ny >= 0)
                    board[ny][nx] = 1;
            }
        }
    }
}

// 消除满行
void clear_lines() {
    for (int y = HEIGHT - 1; y >= 0; y--) {
        int full = 1;
        for (int x = 0; x < WIDTH; x++) {
            if (!board[y][x]) {
                full = 0;
                break;
            }
        }
        if (full) {
            for (int yy = y; yy > 0; yy--)
                memcpy(board[yy], board[yy-1], sizeof(int) * WIDTH);
            memset(board[0], 0, sizeof(int) * WIDTH);
            score += 100;
            y++; // 重新检查当前行
        }
    }
}

// 生成新方块
void spawn_block() {
    cur_shape = rand() % SHAPES;
    cur_rot = 0;
    cur_x = WIDTH / 2 - 2;
    cur_y = -2;
    if (check_collision(cur_shape, cur_rot, cur_x, cur_y)) {
        game_over = 1; // 出生即碰撞，游戏结束
    }
}

// 绘制当前下落方块
void draw_current() {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            if (shapes[cur_shape][cur_rot][i][j]) {
                int nx = cur_x + j;
                int ny = cur_y + i;
                if (ny >= 0) {
                    gotoxy(nx * 2 + 2, ny + 2);
                    printf("[]");
                }
            }
        }
    }
}

// 信号处理（Ctrl+C退出时恢复终端）
void sigint_handler(int sig) {
    show_cursor();
    printf("\n游戏退出，得分: %d\n", score);
    exit(0);
}

int main() {
    signal(SIGINT, sigint_handler);
    srand(time(NULL));
    hide_cursor();
    
    // 初始化面板
    memset(board, 0, sizeof(board));
    spawn_block();
    
    while (!game_over) {
        // 输入处理
        if (kbhit()) {
            int ch = getch();
            if (ch == 27) { // ESC序列（方向键）
                getch(); ch = getch();
                if (ch == 'A' && !check_collision(cur_shape, cur_rot, cur_x, cur_y - 1))
                    cur_y--;
                else if (ch == 'B' && !check_collision(cur_shape, cur_rot, cur_x, cur_y + 1))
                    cur_y++;
                else if (ch == 'C' && !check_collision(cur_shape, cur_rot, cur_x + 1, cur_y))
                    cur_x++;
                else if (ch == 'D' && !check_collision(cur_shape, cur_rot, cur_x - 1, cur_y))
                    cur_x--;
            } else if (ch == 'q' || ch == 'Q') {
                break;
            } else if (ch == ' ') { // 空格直接落底
                while (!check_collision(cur_shape, cur_rot, cur_x, cur_y + 1))
                    cur_y++;
            } else if (ch == 'r' || ch == 'R') { // 旋转（简易）
                int new_rot = (cur_rot + 1) % 4;
                if (!check_collision(cur_shape, new_rot, cur_x, cur_y))
                    cur_rot = new_rot;
            }
        }
        
        // 自然下落
        static int tick = 0;
        usleep(50000); // 控制速度
        if (++tick >= 5) {
            tick = 0;
            if (!check_collision(cur_shape, cur_rot, cur_x, cur_y + 1)) {
                cur_y++;
            } else {
                merge_block();
                clear_lines();
                spawn_block();
            }
        }
        
        // 渲染
        clear_screen();
        draw_board();
        draw_current();
        fflush(stdout);
    }
    
    show_cursor();
    clear_screen();
    printf("游戏结束！最终得分: %d\n", score);
    return 0;  
} 
