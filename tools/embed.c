/* embed: turn a file into a C byte array.
 *
 *   embed <file> <name>
 *
 * Writes `static const unsigned char <name>[]` and `<name>_len` to stdout.
 * Used by `make font` to generate src/font_inter.h. Not part of Eel itself. */
#include <stdio.h>

int main(int argc, char **argv)
{
    FILE *f;
    unsigned long n = 0;
    int c;

    if (argc != 3) {
        fprintf(stderr, "usage: embed <file> <name>\n");
        return 2;
    }
    f = fopen(argv[1], "rb");
    if (!f) {
        perror(argv[1]);
        return 1;
    }

    printf("static const unsigned char %s[] = {", argv[2]);
    while ((c = fgetc(f)) != EOF) {
        printf("%s0x%02x,", (n % 16 == 0) ? "\n" : "", c);
        n++;
    }
    printf("\n};\nstatic const unsigned int %s_len = %luu;\n", argv[2], n);

    fclose(f);
    return 0;
}
