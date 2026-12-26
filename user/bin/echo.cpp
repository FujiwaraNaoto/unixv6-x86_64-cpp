#include "command.hpp"

int main(int argc, char *argv[])
{
    if (argc == 1)
    {
        printf("usage: echo argv1 argv2...\n");
        return 1;
    }

    for (int i = 1; i < argc; i++)
    {
        if (i > 1)
        {
            printf(" ");
        }
        printf("%s", argv[i]);
    }
    printf("\n");
    return 0;
}
