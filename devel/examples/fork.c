// fork.c: a program becomes two, as in Unix. Shows who runs when, and lets one process
// send text to another through a pipe
// tcc fork.c

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

// What the child prints goes into a pipe, and the parent reads it from there
static void read_from_child(void)
{
    int ends[2];
    if (pipe(ends) != 0) {
        perror("pipe");
        exit(1);
    }
    fflush(stdout);                     // otherwise both would print what is waiting there
    pid_t child = fork();
    if (child < 0) {
        perror("fork");
        exit(1);
    }
    if (child == 0) {
        dup2(ends[1], STDOUT_FILENO);
        close(ends[0]);
        close(ends[1]);
        for (int i = 1; i <= 3; i++) printf("line %d from process %d\n", i, (int)getpid());
        exit(0);
    }
    close(ends[1]);
    char text[200];
    int n;
    while ((n = read(ends[0], text, sizeof text)) > 0)
        printf("The parent reads %d characters:\n%.*s", n, n, text);
    close(ends[0]);
    waitpid(child, NULL, 0);
}

int main(void)
{
    int number = 1, status;

    printf("Process %d: number is %d\n", (int)getpid(), number);
    fflush(stdout);
    pid_t child = fork();
    if (child < 0) {
        perror("fork");
        return 1;
    }
    if (child == 0) {
        number = 2;
        printf("Process %d, child of %d: number is now %d\n", (int)getpid(), (int)getppid(),
               number);
        return 7;
    }
    waitpid(child, &status, 0);
    printf("Process %d: child %d has ended with %d, number is still %d\n", (int)getpid(),
           (int)child, WEXITSTATUS(status), number);

    read_from_child();
    return 0;
}
