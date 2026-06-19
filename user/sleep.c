#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc, char *argv[])
{
    int ticks;
    if (argc != 2)
    {
        write(1, "sleep gets 2 arguments\n", 23);
        exit(1);
    }
    ticks = atoi(argv[1]);

    sleep(ticks);
    exit(0);
}
