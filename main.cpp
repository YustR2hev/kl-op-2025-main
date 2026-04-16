#include <atomic>
#include <chrono>
#include <deque>
#include <fcntl.h>
#include <iostream>
#include <mutex>
#include <random>
#include <termios.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace std;

#define RESET "\033[0m"
#define RED "\033[31m"
#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define MAGENTA "\033[35m"
#define CYAN "\033[36m"
#define WHITE "\033[37m"

#define BOLDRED "\033[1m\033[31m"
#define BOLDGREEN "\033[1m\033[32m"
#define BOLDYELLOW "\033[1m\033[33m"
#define BOLDCYAN "\033[1m\033[36m"
#define BOLDWHITE "\033[1m\033[37m"

struct Point {
    int x;
    int y;
};

enum Direction {
    UP,
    DOWN,
    LEFT,
    RIGHT
};

const int WIDTH = 40;
const int HEIGHT = 20;
const int INITIAL_SNAKE_LENGTH = 5;
const int MAX_FOOD = 10;

deque<Point> snake;
vector<Point> food;

mutex direction_mutex;
Direction current_direction = RIGHT;
Direction requested_direction = RIGHT;

atomic<bool> running(true);
atomic<bool> game_over(false);

random_device rd;
mt19937 rng(rd());

int kbhit() {
    termios oldt;
    termios newt;
    int ch;
    int oldf;

    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= static_cast<unsigned>(~(ICANON | ECHO));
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
    termios oldt;
    termios newt;
    int ch;

    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= static_cast<unsigned>(~(ICANON | ECHO));
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);

    ch = getchar();

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    return ch;
}

bool pointsEqual(const Point &a, const Point &b) {
    return a.x == b.x && a.y == b.y;
}

bool snakeContains(const Point &p) {
    for (const Point &segment : snake) {
        if (pointsEqual(segment, p)) {
            return true;
        }
    }
    return false;
}

bool foodContains(const Point &p) {
    for (const Point &item : food) {
        if (pointsEqual(item, p)) {
            return true;
        }
    }
    return false;
}

void initSnake() {
    snake.clear();
    for (int i = 0; i < INITIAL_SNAKE_LENGTH; ++i) {
        snake.push_back({10 - i, 10});
    }
}

void spawnFood() {
    uniform_int_distribution<int> dx(1, WIDTH - 2);
    uniform_int_distribution<int> dy(1, HEIGHT - 2);

    while (static_cast<int>(food.size()) < MAX_FOOD) {
        Point p{dx(rng), dy(rng)};
        if (!snakeContains(p) && !foodContains(p)) {
            food.push_back(p);
        }
    }
}

int getDelay() {
    const int length = static_cast<int>(snake.size());

    if (length <= 10) {
        return 600;
    }

    if (length >= 30) {
        return 300;
    }

    const double ratio = static_cast<double>(length - 10) / 20.0;
    return 600 - static_cast<int>(300.0 * ratio);
}

Point getNextHead(Point head, Direction direction) {
    if (direction == UP) {
        --head.y;
    } else if (direction == DOWN) {
        ++head.y;
    } else if (direction == LEFT) {
        --head.x;
    } else if (direction == RIGHT) {
        ++head.x;
    }

    return head;
}

bool hitsWall(const Point &p) {
    return p.x <= 0 || p.x >= WIDTH - 1 || p.y <= 0 || p.y >= HEIGHT - 1;
}

bool snakeContainsExceptTail(const Point &p) {
    if (snake.empty()) {
        return false;
    }

    for (size_t i = 0; i + 1 < snake.size(); ++i) {
        if (pointsEqual(snake[i], p)) {
            return true;
        }
    }

    return false;
}

bool snakeContainsWhole(const Point &p) {
    for (const Point &segment : snake) {
        if (pointsEqual(segment, p)) {
            return true;
        }
    }
    return false;
}

bool willEatFood(const Point &p) {
    return foodContains(p);
}

void removeFoodAt(const Point &p) {
    for (size_t i = 0; i < food.size(); ++i) {
        if (pointsEqual(food[i], p)) {
            food.erase(food.begin() + static_cast<long>(i));
            return;
        }
    }
}

void draw() {
    cout << "\033[H";

    for (int x = 0; x < WIDTH; ++x) {
        cout << BOLDWHITE << "#" << RESET;
    }
    cout << "\n";

    for (int y = 1; y < HEIGHT - 1; ++y) {
        cout << BOLDWHITE << "#" << RESET;

        for (int x = 1; x < WIDTH - 1; ++x) {
            bool printed = false;

            if (!snake.empty() && snake.front().x == x && snake.front().y == y) {
                cout << BOLDGREEN << "O" << RESET;
                printed = true;
            }

            if (!printed) {
                for (size_t i = 1; i < snake.size(); ++i) {
                    if (snake[i].x == x && snake[i].y == y) {
                        cout << GREEN << "o" << RESET;
                        printed = true;
                        break;
                    }
                }
            }

            if (!printed) {
                for (size_t i = 0; i < food.size(); ++i) {
                    if (food[i].x == x && food[i].y == y) {
                        if (i % 3 == 0) {
                            cout << RED << "*" << RESET;
                        } else if (i % 3 == 1) {
                            cout << YELLOW << "*" << RESET;
                        } else {
                            cout << MAGENTA << "*" << RESET;
                        }
                        printed = true;
                        break;
                    }
                }
            }

            if (!printed) {
                cout << " ";
            }
        }

        cout << BOLDWHITE << "#" << RESET << "\n";
    }

    for (int x = 0; x < WIDTH; ++x) {
        cout << BOLDWHITE << "#" << RESET;
    }
    cout << "\n";

    cout << BOLDCYAN << "Score: " << BOLDYELLOW
         << static_cast<int>(snake.size()) - INITIAL_SNAKE_LENGTH
         << RESET << "\n";
    cout << BOLDCYAN << "Speed delay: " << BOLDYELLOW << getDelay()
         << " ms" << RESET << "\n";
    cout << BOLDCYAN << "Controls: " << BOLDYELLOW
         << "W/A/S/D, ESC to quit" << RESET << "\n";
    cout.flush();
}

void stepGame() {
    spawnFood();

    Direction next_direction;
    {
        lock_guard<mutex> lock(direction_mutex);
        current_direction = requested_direction;
        next_direction = current_direction;
    }

    const Point current_head = snake.front();
    const Point next_head = getNextHead(current_head, next_direction);
    const bool eats_food = willEatFood(next_head);

    if (hitsWall(next_head)) {
        running = false;
        game_over = true;
        return;
    }

    if (eats_food) {
        if (snakeContainsWhole(next_head)) {
            running = false;
            game_over = true;
            return;
        }
    } else {
        if (snakeContainsExceptTail(next_head)) {
            running = false;
            game_over = true;
            return;
        }
    }

    snake.push_front(next_head);

    if (eats_food) {
        removeFoodAt(next_head);
    } else {
        snake.pop_back();
    }

    draw();
}

void gameLoop() {
    draw();

    while (running) {
        stepGame();

        if (!running) {
            break;
        }

        this_thread::sleep_for(chrono::milliseconds(getDelay()));
    }
}

void requestDirection(Direction new_direction) {
    lock_guard<mutex> lock(direction_mutex);

    if (current_direction == UP && new_direction == DOWN) {
        return;
    }
    if (current_direction == DOWN && new_direction == UP) {
        return;
    }
    if (current_direction == LEFT && new_direction == RIGHT) {
        return;
    }
    if (current_direction == RIGHT && new_direction == LEFT) {
        return;
    }

    requested_direction = new_direction;
}

int main() {
    initSnake();
    spawnFood();

    cout << "\033[2J\033[H";
    cout << BOLDCYAN << "╔════════════════════════════════════╗" << RESET << "\n";
    cout << BOLDCYAN << "║             SNAKE GAME             ║" << RESET << "\n";
    cout << BOLDCYAN << "╚════════════════════════════════════╝" << RESET << "\n\n";
    cout << "Use W/A/S/D to move.\n";
    cout << "Press ESC to exit.\n";
    cout << "Press any key to start...";
    cout.flush();

    getch();

    cout << "\033[2J\033[H";
    thread worker(gameLoop);

    while (running) {
        if (kbhit()) {
            const int c = getch();

            if (c == 27) {
                running = false;
                break;
            }

            if (c == 'w' || c == 'W') {
                requestDirection(UP);
            } else if (c == 's' || c == 'S') {
                requestDirection(DOWN);
            } else if (c == 'a' || c == 'A') {
                requestDirection(LEFT);
            } else if (c == 'd' || c == 'D') {
                requestDirection(RIGHT);
            }
        } else {
            this_thread::sleep_for(chrono::milliseconds(10));
        }
    }

    worker.join();

    cout << "\n";
    if (game_over) {
        cout << BOLDRED << "═══════════════════════════════════════" << RESET << "\n";
        cout << BOLDRED << "              GAME OVER               " << RESET << "\n";
        cout << BOLDRED << "═══════════════════════════════════════" << RESET << "\n";
    } else {
        cout << BOLDCYAN << "Game finished." << RESET << "\n";
    }

    cout << BOLDYELLOW << "Final score: "
         << static_cast<int>(snake.size()) - INITIAL_SNAKE_LENGTH
         << RESET << "\n";

    return 0;
}
