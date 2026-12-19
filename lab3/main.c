#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <semaphore.h>
#include <time.h>
#include <errno.h>
#include <string.h>

#define SIZE 1024

typedef struct {
    int state;
    int length;
    char data[SIZE];
} SharedData;

void fail(const char *s)
{
    write(2, s, strlen(s));
    _exit(1);
}

int main(void)
{
    char name[512];
    char c;
    char shm_name[64];
    char empty_name[64];
    char full_name[64];
    int i;
    int fd;
    int shm_fd;
    int pid;
    int status;
    int result;
    SharedData *shared;
    sem_t *empty;
    sem_t *full;
    struct timespec ts;

    i = 0;
    while (i < 511 && read(0, &c, 1) == 1 && c != '\n') {
        if (c != '\r') {
            name[i] = c;
            i++;
        }
    }
    name[i] = 0;

    if (i == 0)
        fail("error: filename\n");

    fd = open(name, O_RDONLY);
    if (fd == -1)
        fail("error: open\n");

    clock_gettime(CLOCK_REALTIME, &ts);
    snprintf(shm_name, sizeof(shm_name), "/lab3_shm_%ld_%ld", (long)getpid(), ts.tv_nsec);
    snprintf(empty_name, sizeof(empty_name), "/lab3_empty_%ld_%ld", (long)getpid(), ts.tv_nsec);
    snprintf(full_name, sizeof(full_name), "/lab3_full_%ld_%ld", (long)getpid(), ts.tv_nsec);

    shm_fd = shm_open(shm_name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (shm_fd == -1)
        fail("error: shm_open\n");

    if (ftruncate(shm_fd, sizeof(SharedData)) == -1)
        fail("error: ftruncate\n");

    shared = mmap(NULL, sizeof(SharedData), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shared == MAP_FAILED)
        fail("error: mmap\n");

    shared->state = 0;
    shared->length = 0;

    empty = sem_open(empty_name, O_CREAT | O_EXCL, 0600, 1);
    if (empty == SEM_FAILED)
        fail("error: sem_open\n");

    full = sem_open(full_name, O_CREAT | O_EXCL, 0600, 0);
    if (full == SEM_FAILED)
        fail("error: sem_open\n");

    pid = fork();
    if (pid == -1)
        fail("error: fork\n");

    if (pid == 0) {
        char *argv[] = {"./child", shm_name, empty_name, full_name, NULL};
        char *envp[] = {NULL};

        if (dup2(fd, 0) == -1)
            _exit(1);
        close(fd);
        close(shm_fd);
        execve("./child", argv, envp);
        _exit(127);
    }

    close(fd);
    close(shm_fd);

    result = 0;
    status = 1;
    while (1) {
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec++;

        if (sem_timedwait(full, &ts) == -1) {
            if (errno == EINTR)
                continue;
            if (errno == ETIMEDOUT) {
                result = waitpid(pid, &status, WNOHANG);
                if (result == pid)
                    break;
                if (result == -1)
                    break;
                continue;
            }
            break;
        }

        if (shared->state == 1) {
            int j = 0;
            while (j < shared->length) {
                if (write(1, &shared->data[j], 1) == -1)
                    break;
                j++;
            }
            sem_post(empty);
            if (j < shared->length)
                break;
        } else {
            sem_post(empty);
            break;
        }
    }

    if (result != pid)
        waitpid(pid, &status, 0);

    sem_close(empty);
    sem_close(full);
    sem_unlink(empty_name);
    sem_unlink(full_name);
    munmap(shared, sizeof(SharedData));
    shm_unlink(shm_name);

    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    return 1;
}
