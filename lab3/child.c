#define _POSIX_C_SOURCE 200809L

#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <semaphore.h>
#include <errno.h>

#define SIZE 1024

typedef struct {
    int state;
    int length;
    char data[SIZE];
} SharedData;

SharedData *shared;
int out_pos;

int wait_sem(sem_t *s)
{
    while (sem_wait(s) == -1) {
        if (errno != EINTR)
            return -1;
    }
    return 0;
}

void put_char(char c)
{
    if (out_pos < SIZE - 1) {
        shared->data[out_pos] = c;
        out_pos++;
    }
}

void put_uint(unsigned long long x)
{
    char s[32];
    int i;

    i = 0;
    if (x == 0) {
        put_char('0');
        return;
    }

    while (x > 0) {
        s[i] = (char)('0' + (x % 10));
        i++;
        x /= 10;
    }

    while (i > 0) {
        i--;
        put_char(s[i]);
    }
}

void put_float(float x)
{
    unsigned long long n;
    int i;

    if (x < 0.0f) {
        put_char('-');
        x = -x;
    }

    n = (unsigned long long)x;
    put_uint(n);
    put_char('.');
    x -= (float)n;

    for (i = 0; i < 6; i++) {
        int d;
        x *= 10.0f;
        d = (int)x;
        if (d > 9)
            d = 9;
        if (d < 0)
            d = 0;
        put_char((char)('0' + d));
        x -= (float)d;
    }
}

void send_result(sem_t *empty, sem_t *full, float result)
{
    if (wait_sem(empty) == -1)
        _exit(1);

    out_pos = 0;
    put_float(result);
    put_char('\n');
    shared->length = out_pos;
    shared->state = 1;

    if (sem_post(full) == -1)
        _exit(1);
}

void send_state(sem_t *empty, sem_t *full, int state)
{
    if (wait_sem(empty) == -1)
        _exit(1);

    shared->length = 0;
    shared->state = state;

    if (sem_post(full) == -1)
        _exit(1);
}

float result;
float int_part;
float frac_value;
float frac_scale;
int have_result;
int in_num;
int got_digit;
int in_frac;
int negative;

void reset_token(void)
{
    in_num = 0;
    got_digit = 0;
    in_frac = 0;
    negative = 0;
    int_part = 0.0f;
    frac_value = 0.0f;
    frac_scale = 1.0f;
}

void reset_line(void)
{
    reset_token();
    result = 0.0f;
    have_result = 0;
}

int finish_number(void)
{
    float num;

    if (!in_num || !got_digit) {
        reset_token();
        return 0;
    }

    num = int_part;
    if (frac_scale > 1.0f)
        num += frac_value / frac_scale;
    if (negative)
        num = -num;

    reset_token();

    if (!have_result) {
        result = num;
        have_result = 1;
        return 0;
    }

    if (num == 0.0f)
        return -1;

    result /= num;
    return 0;
}

int main(int argc, char **argv)
{
    int shm_fd;
    sem_t *empty;
    sem_t *full;
    char c;
    ssize_t r;

    if (argc != 4)
        _exit(1);

    shm_fd = shm_open(argv[1], O_RDWR, 0600);
    if (shm_fd == -1)
        _exit(1);

    shared = mmap(NULL, sizeof(SharedData), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shared == MAP_FAILED)
        _exit(1);

    close(shm_fd);

    empty = sem_open(argv[2], 0);
    if (empty == SEM_FAILED)
        _exit(1);

    full = sem_open(argv[3], 0);
    if (full == SEM_FAILED)
        _exit(1);

    reset_line();

    while ((r = read(0, &c, 1)) > 0) {
        if (c == '\n') {
            if (finish_number()) {
                send_state(empty, full, 2);
                _exit(3);
            }
            if (have_result)
                send_result(empty, full, result);
            reset_line();
        } else if (c == ' ' || c == '\t' || c == '\r') {
            if (finish_number()) {
                send_state(empty, full, 2);
                _exit(3);
            }
        } else if (!in_num && (c == '-' || c == '+')) {
            reset_token();
            in_num = 1;
            negative = (c == '-');
        } else if (c >= '0' && c <= '9') {
            if (!in_num) {
                reset_token();
                in_num = 1;
            }
            got_digit = 1;
            if (!in_frac) {
                int_part = int_part * 10.0f + (float)(c - '0');
            } else {
                frac_value = frac_value * 10.0f + (float)(c - '0');
                frac_scale = frac_scale * 10.0f;
            }
        } else if (c == '.') {
            if (!in_num) {
                reset_token();
                in_num = 1;
                in_frac = 1;
            } else if (!in_frac) {
                in_frac = 1;
            }
        } else {
            if (finish_number()) {
                send_state(empty, full, 2);
                _exit(3);
            }
        }
    }

    if (r == -1) {
        send_state(empty, full, 3);
        _exit(1);
    }

    if (finish_number()) {
        send_state(empty, full, 2);
        _exit(3);
    }

    if (have_result)
        send_result(empty, full, result);

    send_state(empty, full, 0);
    sem_close(empty);
    sem_close(full);
    munmap(shared, sizeof(SharedData));
    _exit(0);
}
