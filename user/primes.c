#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

void filter(int *p_left)
{

    close(p_left[1]);

    int prime;
    int check_if_end;
    check_if_end = read(p_left[0], &prime, sizeof(int));

    if (check_if_end == 0)
    {
        close(p_left[0]);

        exit(0);
    }

    printf("prime %d\n", prime);

    int p_right[2];
    pipe(p_right);
    int pid = fork();
    if (pid == 0)
    {

        filter(p_right);
        close(p_left[0]);
        exit(0);
    }
    else
    {
        int num;

        close(p_right[0]);
        while (read(p_left[0], &num, sizeof(int)) != 0)
        {
            if (num % prime != 0)
            {

                write(p_right[1], &num, sizeof(int));
            }
        }
        close(p_left[0]);
        close(p_right[1]);
        wait(0);
    }
}

int main(int argc, char *argv[])
{
    int p[2];
    pipe(p);

    for (int i = 2; i < 35; i++)
    {
        write(p[1], &i, sizeof(int));
    }
    filter(p);
    exit(0);
}
