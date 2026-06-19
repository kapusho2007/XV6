// Simple grep.  Only supports ^ . * $ operators.

#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

char command[64][64];
char buf[1024];
int match(char *, char *);

void grep(int fd, int argc, char *argv[])
{
    int n, m;

    int curent_comand_num = 0;
    char *p, *q;
    char *args[64];

    m = 0;
    for (int i = 1; i < argc; i++)
    {
        args[i - 1] = argv[i];
        curent_comand_num += 1;
    }
    while ((n = read(fd, buf + m, sizeof(buf) - m - 1)) > 0)
    {

        m += n;
        buf[m] = '\0';
        p = buf;

        while ((q = strchr(p, '\n')) != 0)
        {
            *q = '\0';

            args[curent_comand_num] = p; // p is the command line
            curent_comand_num++;
            args[curent_comand_num] = '\0';
            int pid = fork();
            if (pid == 0)
            {
                exec(args[0], args);
                exit(0);
            }
            else
            {
                wait(0);
            }
            p = q + 1;
            curent_comand_num = argc - 1;
        }

        if (m > 0)
        {
            m -= p - buf;
            memmove(buf, p, m);
        }
    }
}

int main(int argc, char *argv[])
{

    if (argc < 2)
    {
        printf("xargs need to get the command\n");
        exit(0);
    }
    grep(0, argc, argv);
    exit(0);
}

// Regexp matcher from Kernighan & Pike,
// The Practice of Programming, Chapter 9, or
// https://www.cs.princeton.edu/courses/archive/spr09/cos333/beautiful.html

int matchhere(char *, char *);
int matchstar(int, char *, char *);

int match(char *re, char *text)
{
    if (re[0] == '^')
        return matchhere(re + 1, text);
    do
    { // must look at empty string
        if (matchhere(re, text))
            return 1;
    } while (*text++ != '\0');
    return 0;
}

// matchhere: search for re at beginning of text
int matchhere(char *re, char *text)
{
    if (re[0] == '\0')
        return 1;
    if (re[1] == '*')
        return matchstar(re[0], re + 2, text);
    if (re[0] == '$' && re[1] == '\0')
        return *text == '\0';
    if (*text != '\0' && (re[0] == '.' || re[0] == *text))
        return matchhere(re + 1, text + 1);
    return 0;
}

// matchstar: search for c*re at beginning of text
int matchstar(int c, char *re, char *text)
{
    do
    { // a * matches zero or more instances
        if (matchhere(re, text))
            return 1;
    } while (*text != '\0' && (*text++ == c || c == '.'));
    return 0;
}
