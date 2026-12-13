#include <stdio.h>
#include <unistd.h>
#include <errno.h>

int main(void)
{
    unsigned char buffer[4];

    for (;;)
    {
        ssize_t n = read(STDIN_FILENO, buffer, sizeof(buffer));

        if (n > 0)
        {
            printf("read: %zd bytes |", n);

            for (size_t i = 0; i < (size_t)n; i++)
            {
                printf(" %02X", (unsigned int)buffer[i]);
            }

            printf("\n");
        }
        else if (n == 0)
        {
            printf("EOF: input ended\n");
            return 0;
        }
        else
        {
            if (errno == EINTR)
            {
                continue;
            }

            perror("read");
            return 1;
        }
    }
}
