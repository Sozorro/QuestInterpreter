#include <stdio.h>
#include "scan.h"

int main(void)
{
    token tok;
    int i;

    /* Передаём сканеру небольшой текст. */
    scan_init("say");

    /* Первый токен должен быть идентификатором. */
    tok = scan_next();

    if (tok.kind != TOK_IDENT) {
        printf("FAIL: ожидался TOK_IDENT\n");
        scan_free();
        return 1;
    }

    /* Проверяем три последовательных вызова после EOF. */
    for (i = 0; i < 3; i++) {
        tok = scan_next();

        if (tok.kind != TOK_EOF) {
            printf("FAIL: ожидался TOK_EOF\n");
            scan_free();
            return 1;
        }
    }

    scan_free();

    printf("EOF повторяется правильно\n");
    return 0;
}