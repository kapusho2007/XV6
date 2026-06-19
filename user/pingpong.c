#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc, char *argv[])
{
    int p_ping[2];
    int p_pong[2];
    pipe(p_ping);
    pipe(p_pong);
    int pid = fork();

    if (pid == 0)
    {

        int parent_id;
        close(p_ping[1]);
        close(p_pong[0]);
        read(p_ping[0], &parent_id, 4);

        int child_pid = getpid();
        printf("%d: received ping\n", child_pid);

        write(p_pong[1], &child_pid, 4);

        close(p_ping[0]);
        close(p_pong[1]);
        exit(0);
    }
    else
    {

        close(p_ping[0]);
        close(p_pong[1]);

        int parent_pid = getpid();
        int child_pid;

        write(p_ping[1], &parent_pid, 4);

        read(p_pong[0], &child_pid, 4);

        printf("%d: received pong\n", parent_pid);

        close(p_ping[1]);
        close(p_pong[0]);

        wait(0);
    }
    exit(0);
}
