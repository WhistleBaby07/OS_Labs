#define _POSIX_C_SOURCE 200809L

#include <unistd.h>
#include <sys/types.h>
#include <pthread.h>
#include <time.h>

#define MAXN 12
#define MAXT 2048

static double a[MAXN][MAXN];
static unsigned long long fact[MAXN + 1];
static int n;

struct job
{
    unsigned long long lo;
    unsigned long long hi;
    int id;
};

static struct job jobs[MAXT];
static double partial[MAXT];
static pthread_t tids[MAXT];

static void put_char(char c)
{
    if (write(1, &c, 1) != 1)
        _exit(1);
}

static void put_str(const char *s)
{
    unsigned long len = 0;
    const char *p = s;

    while (s[len])
        len++;

    while (len > 0)
    {
        ssize_t w = write(1, p, len);

        if (w <= 0)
            _exit(1);

        p += w;
        len -= (unsigned long)w;
    }
}

static void put_u64(unsigned long long x)
{
    char b[32];
    int i = 0;

    if (x == 0)
    {
        put_char('0');
        return;
    }

    while (x > 0)
    {
        b[i] = (char)('0' + x % 10);
        i++;
        x /= 10;
    }

    while (i > 0)
    {
        i--;
        put_char(b[i]);
    }
}

static void put_double(double x, int prec)
{
    unsigned long long ip;
    double fr;
    int i;

    if (x < 0)
    {
        put_char('-');
        x = -x;
    }

    ip = (unsigned long long)x;
    fr = x - (double)ip;

    put_u64(ip);

    if (prec > 0)
    {
        put_char('.');

        for (i = 0; i < prec; i++)
        {
            int d;

            fr *= 10.0;
            d = (int)fr;

            if (d > 9)
                d = 9;

            if (d < 0)
                d = 0;

            put_char((char)('0' + d));

            fr -= (double)d;
        }
    }
}

static int parse_int(const char *s)
{
    int v = 0;
    int neg = 0;

    if (*s == '-')
    {
        neg = 1;
        s++;
    }

    while (*s >= '0' && *s <= '9')
    {
        v = v * 10 + (*s - '0');
        s++;
    }

    return neg ? -v : v;
}

static double now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

static double perm_sum(unsigned long long lo, unsigned long long hi)
{
    double total = 0.0;
    unsigned long long k;
    int used[MAXN];
    int i;

    for (k = lo; k < hi; k++)
    {
        unsigned long long rest = k;
        int sign = 1;
        double prod = 1.0;

        for (i = 0; i < n; i++)
            used[i] = 0;

        for (i = 0; i < n; i++)
        {
            unsigned long long f = fact[n - 1 - i];
            unsigned long long d = rest / f;
            unsigned long long cnt = 0;
            int idx = 0;

            rest -= d * f;

            if (d & 1)
                sign = -sign;

            while (1)
            {
                if (!used[idx])
                {
                    if (cnt == d)
                        break;
                    cnt++;
                }
                idx++;
            }

            used[idx] = 1;
            prod *= a[i][idx];

            if (prod == 0.0)
                break;
        }

        total += (double)sign * prod;
    }

    return total;
}

static void *worker(void *p)
{
    struct job *jb = (struct job *)p;

    partial[jb->id] = perm_sum(jb->lo, jb->hi);

    return 0;
}

int main(int argc, char **argv)
{
    int threads;
    int i;
    int j;
    double seq_det;
    double par_det;
    double t0;
    double t1;
    double t2;
    double t3;
    double seq_ms;
    double par_ms;
    double speedup;
    double eff;
    unsigned long long total;
    unsigned long long cur;
    unsigned long long seed = 88172645463325252ULL;

    if (argc < 3)
    {
        put_str("usage: ./main <threads> <n>\n");
        return 1;
    }

    threads = parse_int(argv[1]);
    n = parse_int(argv[2]);

    if (threads < 1 || threads > MAXT || n < 1 || n > MAXN)
    {
        put_str("error: bad arguments\n");
        return 1;
    }

    fact[0] = 1;

    for (i = 1; i <= n; i++)
        fact[i] = fact[i - 1] * (unsigned long long)i;

    for (i = 0; i < n; i++)
    {
        for (j = 0; j < n; j++)
        {
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            a[i][j] = (double)((int)((seed >> 33) % 19) - 9);
        }
    }

    put_str("pid: ");
    put_u64((unsigned long long)getpid());
    put_char('\n');

    total = fact[n];

    t0 = now_ms();
    seq_det = perm_sum(0, total);
    t1 = now_ms();
    seq_ms = t1 - t0;

    cur = 0;

    for (i = 0; i < threads; i++)
    {
        unsigned long long cnt = total / (unsigned long long)threads;

        if ((unsigned long long)i < total % (unsigned long long)threads)
            cnt++;

        jobs[i].lo = cur;
        jobs[i].hi = cur + cnt;
        jobs[i].id = i;
        cur += cnt;
    }

    t2 = now_ms();

    for (i = 0; i < threads; i++)
    {
        if (pthread_create(&tids[i], 0, worker, &jobs[i]) != 0)
        {
            put_str("error: pthread_create\n");
            return 1;
        }
    }

    for (i = 0; i < threads; i++)
        pthread_join(tids[i], 0);

    t3 = now_ms();
    par_ms = t3 - t2;

    par_det = 0.0;

    for (i = 0; i < threads; i++)
        par_det += partial[i];

    if (par_ms <= 0.0)
        par_ms = 0.001;

    speedup = seq_ms / par_ms;
    eff = speedup / (double)threads;

    put_str("sequential det: ");
    put_double(seq_det, 1);
    put_char('\n');

    put_str("parallel det:   ");
    put_double(par_det, 1);
    put_char('\n');

    put_str("threads: ");
    put_u64((unsigned long long)threads);
    put_char('\n');

    put_str("seq time ms: ");
    put_double(seq_ms, 3);
    put_char('\n');

    put_str("par time ms: ");
    put_double(par_ms, 3);
    put_char('\n');

    put_str("speedup: ");
    put_double(speedup, 3);
    put_char('\n');

    put_str("efficiency: ");
    put_double(eff, 3);
    put_char('\n');

    return 0;
}