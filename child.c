#define _POSIX_C_SOURCE 200809L

#include <unistd.h>
#include <sys/types.h>

float result;
float int_part;
float frac_value;
float frac_scale;

int have_result;
int in_num;
int got_digit;
int in_frac;
int negative;

void put_char(char c)
{
    if (write(1, &c, 1) == -1)
        _exit(1);
}

void put_uint(unsigned long long x)
{
    char s[32];
    int i;

    i = 0;

    if (x == 0)
    {
        put_char('0');
        return;
    }

    while (x > 0)
    {
        s[i] = (char)('0' + (x % 10));
        i++;
        x /= 10;
    }

    while (i > 0)
    {
        i--;
        put_char(s[i]);
    }
}

void put_float(float x)
{
    unsigned long long n;
    int i;

    if (x < 0.0f)
    {
        put_char('-');
        x = -x;
    }

    n = (unsigned long long)x;

    put_uint(n);
    put_char('.');

    x -= (float)n;

    for (i = 0; i < 6; i++)
    {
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

    if (!in_num || !got_digit)
    {
        reset_token();
        return 0;
    }

    num = int_part;

    if (frac_scale > 1.0f)
        num += frac_value / frac_scale;

    if (negative)
        num = -num;

    reset_token();

    if (!have_result)
    {
        result = num;
        have_result = 1;
        return 0;
    }

    if (num == 0.0f)
        return -1;

    result /= num;

    return 0;
}

int main(void)
{
    char c;
    ssize_t r;

    reset_line();

    while ((r = read(0, &c, 1)) > 0)
    {
        if (c == '\n')
        {
            if (finish_number())
                _exit(3);

            if (have_result)
            {
                put_float(result);
                put_char('\n');
            }

            reset_line();
        }
        else if (c == ' ' || c == '\t' || c == '\r')
        {
            if (finish_number())
                _exit(3);
        }
        else if (!in_num && (c == '-' || c == '+'))
        {
            reset_token();
            in_num = 1;
            negative = (c == '-');
        }
        else if (c >= '0' && c <= '9')
        {
            if (!in_num)
            {
                reset_token();
                in_num = 1;
            }

            got_digit = 1;

            if (!in_frac)
            {
                int_part = int_part * 10.0f + (float)(c - '0');
            }
            else
            {
                frac_value = frac_value * 10.0f + (float)(c - '0');
                frac_scale = frac_scale * 10.0f;
            }
        }
        else if (c == '.')
        {
            if (!in_num)
            {
                reset_token();
                in_num = 1;
                in_frac = 1;
            }
            else if (!in_frac)
            {
                in_frac = 1;
            }
        }
        else
        {
            if (finish_number())
                _exit(3);
        }
    }

    if (r == -1)
        _exit(1);

    if (finish_number())
        _exit(3);

    if (have_result)
    {
        put_float(result);
        put_char('\n');
    }

    _exit(0);
}