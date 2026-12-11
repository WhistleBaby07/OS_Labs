#define _POSIX_C_SOURCE 200809L

#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>

void fail(const char *s)
{
    unsigned long n;

    n = 0;
    while (s[n])
        n++;

    (void)write(2, s, n);
    _exit(1);
}

int main(void)
{
    char name[512];
    char c;
    char buf[1024];
    int i;
    int fd;
    int p[2];
    int pid;
    int status;
    ssize_t r;
    ssize_t j;

    i = 0;

    while (i < 511 && read(0, &c, 1) == 1 && c != '\n')
    {
        if (c != '\r')
        {
            name[i] = c;
            i++;
        }
    }

    name[i] = 0;

    fd = open(name, O_RDONLY);

    if (fd == -1)
        fail("error: open\n");

    if (pipe(p) == -1)
        fail("error: pipe\n");

    pid = fork();

    if (pid == -1)
        fail("error: fork\n");

    if (pid == 0)
    {
        char *argv[] = {"./child", 0};
        char *envp[] = {0};

        close(p[0]);

        if (dup2(fd, 0) == -1)
            _exit(1);

        if (dup2(p[1], 1) == -1)
            _exit(1);

        close(fd);
        close(p[1]);

        execve("./child", argv, envp);

        _exit(127);
    }

    close(p[1]);
    close(fd);

    while ((r = read(p[0], buf, sizeof(buf))) > 0)
    {
        for (j = 0; j < r; j++)
        {
            if (write(1, &buf[j], 1) == -1)
                _exit(1);
        }
    }

    if (r == -1)
        _exit(1);

    close(p[0]);

    if (waitpid(pid, &status, 0) == -1)
        _exit(1);

    if (WIFEXITED(status))
        _exit(WEXITSTATUS(status));

    _exit(1);
}