#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

/* ------------------------- Prototipos ------------------------- */
int  ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int  BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombreantiguo, char *nombrenuevo);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_DATOS *memdatos, char *nombre);
void GuardarParticion(FILE *fich, EXT_SIMPLE_SUPERBLOCK *superbloque, EXT_BYTE_MAPS *bytemaps, EXT_BLQ_INODOS *inodos, EXT_ENTRADA_DIR *directorio, EXT_DATOS *memdatos);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,EXT_BYTE_MAPS *bytemaps, EXT_SIMPLE_SUPERBLOCK *superbloque, char *nombre);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_BYTE_MAPS *bytemaps, EXT_SIMPLE_SUPERBLOCK *superbloque, EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino);
/* ------------------------- main ------------------------- */
int main()
{
    char comando[LONGITUD_COMANDO];
    char orden[LONGITUD_COMANDO];
    char argumento1[LONGITUD_COMANDO];
    char argumento2[LONGITUD_COMANDO];

    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];   /* el disco entero: 100 bloques */
    FILE *fent;

    fent = fopen("particion.bin", "r+b");         /* lectura y escritura binaria */
    if (fent == NULL) {
        printf("ERROR: no se puede abrir particion.bin\n");
        return 1;
    }

    /* fread devuelve cuántos bloques ha leído; deben ser los 100 */
    if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        printf("ERROR: particion.bin no tiene %d bloques\n", MAX_BLOQUES_PARTICION);
        fclose(fent);
        return 1;
    }

    /* Repartimos los bloques en sus estructuras */
    memcpy(&ext_superblock, &datosfich[0], SIZE_BLOQUE);
    memcpy(&ext_bytemaps,   &datosfich[1], SIZE_BLOQUE);
    memcpy(&ext_blq_inodos, &datosfich[2], SIZE_BLOQUE);
    memcpy(directorio,      &datosfich[3], sizeof(directorio));   /* 400 bytes, no 512 */
    memcpy(memdatos,        &datosfich[4], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    /* Bucle de tratamiento de comandos */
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
        if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
            continue;
        }
        if (strcmp(orden, "rename") == 0) {
            if (Renombrar(directorio, &ext_blq_inodos,
                        argumento1, argumento2)) {
                GuardarParticion(fent, &ext_superblock, &ext_bytemaps,
                                &ext_blq_inodos, directorio, memdatos);
            }
            continue;
        }
        if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos,
                    memdatos, argumento1);
            continue;
        }        
        if (strcmp(orden, "salir") == 0) {
            fclose(fent);
            return 0;
        }
        if (strcmp(orden, "remove") == 0) {
            if (Borrar(directorio, &ext_blq_inodos,
                    &ext_bytemaps, &ext_superblock, argumento1)) {

                GuardarParticion(fent, &ext_superblock, &ext_bytemaps,
                                &ext_blq_inodos, directorio, memdatos);
            }

            continue;
        }
        if (strcmp(orden, "copy") == 0) {
            if (Copiar(directorio, &ext_blq_inodos,
                    &ext_bytemaps, &ext_superblock,
                    memdatos, argumento1, argumento2)) {

                GuardarParticion(fent, &ext_superblock, &ext_bytemaps,
                                &ext_blq_inodos, directorio, memdatos);
            }

            continue;
        }    
    }
}

/* ------------------------- Comprobación de comandos ------------------------- */

/* Devuelve 0 si el comando es válido; distinto de 0 si hay que volver a pedir */
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    const char *validos[] = {"bytemaps", "copy", "dir", "info",
                             "imprimir", "rename", "remove", "salir"};
    int i;

    orden[0] = argumento1[0] = argumento2[0] = '\0';
    sscanf(strcomando, "%99s %99s %99s", orden, argumento1, argumento2);

    if (orden[0] == '\0')                   /* línea vacía: pedir otra sin error */
        return 1;

    for (i = 0; orden[i]; i++)              /* la orden no distingue mayúsculas */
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

/* ------------------------- info y bytemaps ------------------------- */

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

/* ------------------------- dir ------------------------- */

/* Devuelve el índice de la entrada con ese nombre, o -1 si no existe.
   Salta la entrada 0 ('.') y las vacías. Distingue mayúsculas. */
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre)
{
    int i;
    (void)inodos;
    for (i = 1; i < MAX_FICHEROS; i++)
        if (directorio[i].dir_inodo != NULL_INODO &&
            strcmp(directorio[i].dir_nfich, nombre) == 0)
            return i;
    return -1;
}

void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    int i, j;
    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO)
            continue;
        EXT_SIMPLE_INODE *ino = &inodos->blq_inodos[directorio[i].dir_inodo];
        printf("%-17s tamaño:%u\tinodo:%u bloques:",
               directorio[i].dir_nfich, ino->size_fichero, directorio[i].dir_inodo);
        for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
            if (ino->i_nbloque[j] != NULL_BLOQUE)
                printf(" %u", ino->i_nbloque[j]);
        printf("\n");
    }
}

int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo)
{
    int entrada;

    if (strlen(nombrenuevo) >= LEN_NFICH) {
        printf("ERROR: Nombre demasiado largo\n");
        return 0;
    }

    entrada = BuscaFich(directorio, inodos, nombreantiguo);

    if (entrada == -1) {
        printf("ERROR: Fichero no encontrado\n");
        return 0;
    }

    if (BuscaFich(directorio, inodos, nombrenuevo) != -1) {
        printf("ERROR: Ya existe un fichero con ese nombre\n");
        return 0;
    }

    memset(directorio[entrada].dir_nfich, 0, LEN_NFICH);

    strncpy(directorio[entrada].dir_nfich,
            nombrenuevo, LEN_NFICH - 1);

    printf("Fichero renombrado correctamente\n");

    return 1;
}

int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre)
{
    int entrada;
    int i;
    unsigned int restantes;
    unsigned int cantidad;
    EXT_SIMPLE_INODE *inodo;

    entrada = BuscaFich(directorio, inodos, nombre);

    if (entrada == -1) {
        printf("ERROR: Fichero no encontrado\n");
        return 0;
    }

    inodo = &inodos->blq_inodos[directorio[entrada].dir_inodo];

    restantes = inodo->size_fichero;

    for (i = 0; i < MAX_NUMS_BLOQUE_INODO && restantes > 0; i++) {

        if (inodo->i_nbloque[i] == NULL_BLOQUE)
            break;

        cantidad = restantes > SIZE_BLOQUE
                  ? SIZE_BLOQUE
                  : restantes;

        fwrite(memdatos[inodo->i_nbloque[i] - PRIM_BLOQUE_DATOS].dato,
               1, cantidad, stdout);

        restantes -= cantidad;
    }

    printf("\n");

    return 1;
}

void GuardarParticion(FILE *fich, EXT_SIMPLE_SUPERBLOCK *superbloque,
                      EXT_BYTE_MAPS *bytemaps, EXT_BLQ_INODOS *inodos,
                      EXT_ENTRADA_DIR *directorio, EXT_DATOS *memdatos)
{
    unsigned char relleno[SIZE_BLOQUE -
                          MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR)] = {0};

    fseek(fich, 0, SEEK_SET);

    fwrite(superbloque, 1, SIZE_BLOQUE, fich);

    fwrite(bytemaps, 1, SIZE_BLOQUE, fich);

    fwrite(inodos, 1, SIZE_BLOQUE, fich);

    fwrite(directorio, 1,
           MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR), fich);

    fwrite(relleno, 1, sizeof(relleno), fich);

    fwrite(memdatos, 1,
           MAX_BLOQUES_DATOS * SIZE_BLOQUE, fich);

    fflush(fich);
}

int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *bytemaps, EXT_SIMPLE_SUPERBLOCK *superbloque,
           char *nombre)
{
    int entrada;
    int numinodo;
    int i;
    int numbloque;

    EXT_SIMPLE_INODE *inodo;

    entrada = BuscaFich(directorio, inodos, nombre);

    if (entrada == -1) {
        printf("ERROR: Fichero no encontrado\n");
        return 0;
    }

    numinodo = directorio[entrada].dir_inodo;

    inodo = &inodos->blq_inodos[numinodo];

    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {

        if (inodo->i_nbloque[i] == NULL_BLOQUE)
            continue;

        numbloque = inodo->i_nbloque[i];

        bytemaps->bmap_bloques[numbloque] = 0;
        superbloque->s_free_blocks_count++;

        inodo->i_nbloque[i] = NULL_BLOQUE;
    }

    bytemaps->bmap_inodos[numinodo] = 0;

    superbloque->s_free_inodes_count++;

    inodo->size_fichero = 0;

    memset(directorio[entrada].dir_nfich, 0, LEN_NFICH);

    directorio[entrada].dir_inodo = NULL_INODO;

    printf("Fichero eliminado correctamente\n");

    return 1;
}

int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *bytemaps, EXT_SIMPLE_SUPERBLOCK *superbloque,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino)
{
    int entradaorigen;
    int entradalibre = -1;
    int inodolibre = -1;
    int i;
    int j;
    int bloque;
    int bloquesnecesarios;
    int bloqueslibres = 0;

    EXT_SIMPLE_INODE *inodoorigen;
    EXT_SIMPLE_INODE *inododestino;

    entradaorigen = BuscaFich(directorio, inodos, nombreorigen);

    if (entradaorigen == -1) {
        printf("ERROR: Fichero origen no encontrado\n");
        return 0;
    }

    if (BuscaFich(directorio, inodos, nombredestino) != -1) {
        printf("ERROR: El fichero destino ya existe\n");
        return 0;
    }

    if (strlen(nombredestino) >= LEN_NFICH) {
        printf("ERROR: Nombre demasiado largo\n");
        return 0;
    }

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO) {
            entradalibre = i;
            break;
        }
    }

    for (i = 3; i < MAX_INODOS; i++) {
        if (bytemaps->bmap_inodos[i] == 0) {
            inodolibre = i;
            break;
        }
    }

    if (entradalibre == -1 || inodolibre == -1) {
        printf("ERROR: No hay espacio para crear el fichero\n");
        return 0;
    }

    inodoorigen = &inodos->blq_inodos[
        directorio[entradaorigen].dir_inodo];

    bloquesnecesarios =
        (inodoorigen->size_fichero + SIZE_BLOQUE - 1) / SIZE_BLOQUE;

    for (i = PRIM_BLOQUE_DATOS; i < MAX_BLOQUES_PARTICION; i++) {
        if (bytemaps->bmap_bloques[i] == 0)
            bloqueslibres++;
    }

    if (bloqueslibres < bloquesnecesarios) {
        printf("ERROR: No hay bloques de datos suficientes\n");
        return 0;
    }

    inododestino = &inodos->blq_inodos[inodolibre];

    inododestino->size_fichero = inodoorigen->size_fichero;

    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        inododestino->i_nbloque[i] = NULL_BLOQUE;
    }

    bytemaps->bmap_inodos[inodolibre] = 1;

    superbloque->s_free_inodes_count--;

    for (i = 0; i < bloquesnecesarios; i++) {

        for (bloque = PRIM_BLOQUE_DATOS;
             bloque < MAX_BLOQUES_PARTICION; bloque++) {

            if (bytemaps->bmap_bloques[bloque] == 0)
                break;
        }

        if (bloque == MAX_BLOQUES_PARTICION) {
            printf("ERROR: No quedan bloques libres\n");
            return 0;
        }

        inododestino->i_nbloque[i] = bloque;

        bytemaps->bmap_bloques[bloque] = 1;

        superbloque->s_free_blocks_count--;

        j = inodoorigen->i_nbloque[i] - PRIM_BLOQUE_DATOS;

        memcpy(memdatos[bloque - PRIM_BLOQUE_DATOS].dato,
               memdatos[j].dato,
               SIZE_BLOQUE);
    }

    strncpy(directorio[entradalibre].dir_nfich,
            nombredestino, LEN_NFICH - 1);

    directorio[entradalibre].dir_nfich[LEN_NFICH - 1] = '\0';

    directorio[entradalibre].dir_inodo = inodolibre;

    printf("Fichero copiado correctamente\n");

    return 1;
}