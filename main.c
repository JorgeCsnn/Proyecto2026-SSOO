#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

int  ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);

int main()
{
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];   /* el disco entero: 100 bloques */
    FILE *fent;

    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];

    char comando[LONGITUD_COMANDO];
    char orden[LONGITUD_COMANDO];
    char argumento1[LONGITUD_COMANDO];
    char argumento2[LONGITUD_COMANDO];

    fent = fopen("particion.bin", "r+b");         /* lectura y escritura binaria */
    if (fent == NULL) {
        printf("ERROR: no se puede abrir particion.bin\n");
        return 1;
    }

    /* fread devuelve cuantos bloques ha leido; deben ser los 100 */
    if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        printf("ERROR: particion.bin no tiene %d bloques\n", MAX_BLOQUES_PARTICION);
        fclose(fent);
        return 1;
    }

    memcpy(&ext_superblock, &datosfich[0], SIZE_BLOQUE);
    memcpy(&ext_bytemaps,   &datosfich[1], SIZE_BLOQUE);
    memcpy(&ext_blq_inodos, &datosfich[2], SIZE_BLOQUE);
    memcpy(directorio,      &datosfich[3], sizeof(directorio));
    memcpy(memdatos,        &datosfich[4], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    for (;;) {
        do {
            printf(">> ");
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL)
                strcpy(comando, "salir\n");          /* Ctrl+D = salir */
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
            continue;
        }
        if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
            continue;
        }
        if (strcmp(orden, "salir") == 0) {
            fclose(fent);
            return 0;
        }
    }
}

/* Devuelve 0 si el comando es valido; distinto de 0 si hay que volver a pedir */
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    const char *validos[] = {"bytemaps", "copy", "dir", "info",
                             "imprimir", "rename", "remove", "salir"};
    int i;

    orden[0] = argumento1[0] = argumento2[0] = '\0';
    sscanf(strcomando, "%99s %99s %99s", orden, argumento1, argumento2);

    if (orden[0] == '\0')                   /* linea vacia: pedir otra sin error */
        return 1;

    for (i = 0; orden[i]; i++)              /* la orden no distingue mayusculas */
        orden[i] = tolower((unsigned char)orden[i]);

    for (i = 0; i < 8; i++) {
        if (strcmp(orden, validos[i]) == 0) {
            if ((strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0)
                && argumento1[0] == '\0') {
                printf("ERROR: Uso: %s <fichero>\n", orden);
                return 1;
            }
            if ((strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0)
                && argumento2[0] == '\0') {
                printf("ERROR: Uso: %s <origen> <destino>\n", orden);
                return 1;
            }
            return 0;
        }
    }
    printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
    return 1;
}

void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    printf("Bloque %u Bytes\n", psup->s_block_size);
    printf("inodos particion = %u\n", psup->s_inodes_count);
    printf("inodos libres = %u\n", psup->s_free_inodes_count);
    printf("Bloques particion = %u\n", psup->s_blocks_count);
    printf("Bloques libres = %u\n", psup->s_free_blocks_count);
    printf("Primer bloque de datos = %u\n", psup->s_first_data_block);
}

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps)
{
    int i;
    printf("Inodos :");
    for (i = 0; i < MAX_INODOS; i++)
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    printf("\nBloques [0-25] :");
    for (i = 0; i < 25; i++)
        printf("%d ", ext_bytemaps->bmap_bloques[i]);
    printf("\n");
}