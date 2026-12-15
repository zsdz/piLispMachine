#include <stdlib.h>
#include "kernel.h"
#include "util.h"
#include <unistd.h>
#include <fcntl.h>

char *my_strdup(const char *str)
{
    if (str == NULL)
        return NULL;

    char *strat = (char *)str;
    int len = 0;
    while (*str++ != '\0')
        len++;
    char *ret = (char *)malloc(len + 1);

    while ((*ret++ = *strat++) != '\0')
    {
    }

    return ret - (len + 1);
}

ssize_t my_getline(char **lineptr, size_t *n, FILE *stream)
{
    if (lineptr == NULL || n == NULL || stream == NULL)
    {
        return -1; 
    }

    size_t capacity = *n; 
    size_t length = 0;   
    int c;

    if (capacity == 0)
    {
        capacity = 128; 
        *lineptr = (char *)malloc(capacity);
        if (*lineptr == NULL)
        {
            return -1; 
        }
    }

    while ((c = fgetc(stream)) != EOF)
    {
        if (c == '\n')
        {
            break;
        }

        if (length + 1 >= capacity)
        {
            capacity *= 2; 
            *lineptr = (char *)realloc(*lineptr, capacity);
            if (*lineptr == NULL)
            {
                return -1; 
            }
        }

        
        (*lineptr)[length++] = (char)c;
    }

    if (length == 0 && c == EOF)
    {
        return -1;
    }

    (*lineptr)[length] = '\0';

    *n = capacity;
    return length;
}

int file_exists(const char *filename)
{
    FILE *file = fopen(filename, "r");
    if (file)
    {
        fclose(file);
        return 1;
    }
    return 0;
}