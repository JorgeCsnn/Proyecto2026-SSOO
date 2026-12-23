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
    /* Buffers donde se guarda la línea escrita por el usuario y cada trozo ya separado */
    char comando[LONGITUD_COMANDO];
    char orden[LONGITUD_COMANDO];
    char argumento1[LONGITUD_COMANDO];
    char argumento2[LONGITUD_COMANDO];

    /* Copias en RAM de las secciones del sistema de archivos para operar rápido */
    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];   /* el disco entero: 100 bloques */
    FILE *fent;

    /* Se abre con r+b para poder leer el disco virtual y sobrescribirlo cuando haya cambios */
    fent = fopen("particion.bin", "r+b");         /* lectura y escritura binaria */
    if (fent == NULL) {
        /* Si no existe o no hay permisos, no podemos montar la partición */
        printf("ERROR: no se puede abrir particion.bin\n");
        return 1;
    }

    /* fread devuelve cuántos bloques ha leído; deben ser los 100 */
    if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        /* Evitamos trabajar con una imagen incompleta o corrupta */
        printf("ERROR: particion.bin no tiene %d bloques\n", MAX_BLOQUES_PARTICION);
        fclose(fent);
        return 1;
    }

    /* Repartimos los bloques en sus estructuras */
    /* Cada bloque de la imagen tiene un rol fijo: 0 superbloque, 1 bytemaps, 2 inodos */
    memcpy(&ext_superblock, &datosfich[0], SIZE_BLOQUE);
    memcpy(&ext_bytemaps,   &datosfich[1], SIZE_BLOQUE);
    memcpy(&ext_blq_inodos, &datosfich[2], SIZE_BLOQUE);
    /* El bloque 3 guarda la tabla de entradas; el resto del bloque es relleno */
    memcpy(directorio,      &datosfich[3], sizeof(directorio));   /* 400 bytes, no 512 */
    /* A partir del bloque 4 empiezan los bloques utilizables para datos de archivos */
    memcpy(memdatos,        &datosfich[4], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    /* Bucle de tratamiento de comandos */
    for (;;) {
        /* Repite el prompt hasta que el usuario introduzca una orden con sintaxis válida */
        do {
            printf(">> ");
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL)
                strcpy(comando, "salir\n");          /* Ctrl+D = salir */
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        /* Consulta la información general del superbloque sin tocar el archivo */
        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
            continue;
        }
        /* Muestra el estado de ocupación de inodos y de los primeros bloques */
        if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
            continue;
        }
        /* Lista los ficheros activos con su tamaño, inodo y bloques asignados */
        if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
            continue;
        }
        /* Renombra un fichero y, solo si ha ido bien, vuelca la partición a disco */
        if (strcmp(orden, "rename") == 0) {
            if (Renombrar(directorio, &ext_blq_inodos,
                        argumento1, argumento2)) {
                GuardarParticion(fent, &ext_superblock, &ext_bytemaps,
                                &ext_blq_inodos, directorio, memdatos);
            }
            continue;
        }
        /* Muestra por pantalla el contenido útil de un fichero según su tamaño */
        if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos,
                    memdatos, argumento1);
            continue;
        }
        /* Cierra el descriptor del archivo y termina el programa limpiamente */
        if (strcmp(orden, "salir") == 0) {
            fclose(fent);
            return 0;
        }
        /* Borra un fichero, libera sus recursos y guarda el nuevo estado en particion.bin */
        if (strcmp(orden, "remove") == 0) {
            if (Borrar(directorio, &ext_blq_inodos,
                    &ext_bytemaps, &ext_superblock, argumento1)) {

                GuardarParticion(fent, &ext_superblock, &ext_bytemaps,
                                &ext_blq_inodos, directorio, memdatos);
            }

            continue;
        }
        /* Duplica un fichero en otro inodo/bloques y persiste el cambio si todo encaja */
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
    /* Lista blanca de órdenes admitidas por el intérprete */
    const char *validos[] = {"bytemaps", "copy", "dir", "info",
                             "imprimir", "rename", "remove", "salir"};
    int i;

    /* Vaciamos las salidas antes de parsear para no reutilizar datos de otra iteración */
    orden[0] = argumento1[0] = argumento2[0] = '\0';
    /* Extrae hasta tres tokens separados por espacios limitando longitudes */
    sscanf(strcomando, "%99s %99s %99s", orden, argumento1, argumento2);

    if (orden[0] == '\0')                   /* línea vacía: pedir otra sin error */
        return 1;

    for (i = 0; orden[i]; i++)              /* la orden no distingue mayúsculas */
        /* Cast a unsigned char para evitar comportamiento indefinido en tolower */
        orden[i] = tolower((unsigned char)orden[i]);

    /* Comprobamos si la orden coincide con alguna conocida y exigimos sus argumentos */
    for (i = 0; i < 8; i++) {
        if (strcmp(orden, validos[i]) == 0) {
            /* imprimir y remove necesitan al menos el nombre del fichero */
            if ((strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0)
                && argumento1[0] == '\0') {
                printf("ERROR: Uso: %s <fichero>\n", orden);
                return 1;
            }
            /* rename y copy necesitan origen y destino */
            if ((strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0)
                && argumento2[0] == '\0') {
                printf("ERROR: Uso: %s <origen> <destino>\n", orden);
                return 1;
            }
            return 0;
        }
    }

    /* Cualquier otra palabra se rechaza y se vuelve a pedir comando */
    printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
    return 1;
}

/* ------------------------- info y bytemaps ------------------------- */

void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    /* Lee campos del superbloque: tamaño de bloque, totales y libres */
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
    /* Recorre el mapa de inodos completo para ver cuáles están en uso (1) o libres (0) */
    printf("Inodos :");
    for (i = 0; i < MAX_INODOS; i++)
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    /* Muestra solo los primeros 25 bloques por legibilidad en consola */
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
    /* Silencia el aviso de parámetro sin usar manteniendo la firma esperada */
    (void)inodos;
    /* Recorre las entradas válidas buscando coincidencia exacta de nombre */
    for (i = 1; i < MAX_FICHEROS; i++)
        if (directorio[i].dir_inodo != NULL_INODO &&
            strcmp(directorio[i].dir_nfich, nombre) == 0)
            return i;
    return -1;
}

void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    int i, j;
    /* Itera sobre el directorio saltando la entrada raíz/reservada y las libres */
    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO)
            continue;
        /* Accede al inodo del fichero para consultar su tamaño real y sus bloques */
        EXT_SIMPLE_INODE *ino = &inodos->blq_inodos[directorio[i].dir_inodo];
        printf("%-17s tamaño:%u\tinodo:%u bloques:",
               directorio[i].dir_nfich, ino->size_fichero, directorio[i].dir_inodo);
        /* Imprime únicamente los punteros de bloque asignados (distintos de NULL_BLOQUE) */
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

    /* Comprueba que el nuevo nombre quepa dejando sitio para el '\0' final */
    if (strlen(nombrenuevo) >= LEN_NFICH) {
        printf("ERROR: Nombre demasiado largo\n");
        return 0;
    }

    /* Verifica que el fichero a renombrar exista */
    entrada = BuscaFich(directorio, inodos, nombreantiguo);

    if (entrada == -1) {
        printf("ERROR: Fichero no encontrado\n");
        return 0;
    }

    /* Impide colisiones con otro fichero ya existente */
    if (BuscaFich(directorio, inodos, nombrenuevo) != -1) {
        printf("ERROR: Ya existe un fichero con ese nombre\n");
        return 0;
    }

    /* Limpia el campo de nombre para no dejar restos del nombre previo */
    memset(directorio[entrada].dir_nfich, 0, LEN_NFICH);

    /* Copia el nuevo nombre truncando de forma segura al límite del buffer */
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

    /* Localiza el fichero en el directorio antes de leer su inodo */
    entrada = BuscaFich(directorio, inodos, nombre);

    if (entrada == -1) {
        printf("ERROR: Fichero no encontrado\n");
        return 0;
    }

    inodo = &inodos->blq_inodos[directorio[entrada].dir_inodo];

    /* Controla cuántos bytes faltan por mostrar para no pasarse del tamaño real */
    restantes = inodo->size_fichero;

    /* Recorre los bloques directos del inodo mientras queden bytes y bloques válidos */
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO && restantes > 0; i++) {

        if (inodo->i_nbloque[i] == NULL_BLOQUE)
            break;

        /* En el último bloque solo se imprimen los bytes que restan */
        cantidad = restantes > SIZE_BLOQUE
                  ? SIZE_BLOQUE
                  : restantes;

        /* Ajusta el número de bloque absoluto a la base de memdatos */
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
    /* Bytes a cero para completar el bloque 3 tras la tabla de directorio */
    unsigned char relleno[SIZE_BLOQUE -
                          MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR)] = {0};

    /* Vuelve al inicio del archivo para reescribir la imagen completa en orden */
    fseek(fich, 0, SEEK_SET);

    /* Escribe cada estructura en su bloque correspondiente */
    fwrite(superbloque, 1, SIZE_BLOQUE, fich);

    fwrite(bytemaps, 1, SIZE_BLOQUE, fich);

    fwrite(inodos, 1, SIZE_BLOQUE, fich);

    fwrite(directorio, 1,
           MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR), fich);

    /* Añade el relleno para mantener la alineación del bloque de directorio */
    fwrite(relleno, 1, sizeof(relleno), fich);

    /* Escribe todos los bloques de datos al final de la partición */
    fwrite(memdatos, 1,
           MAX_BLOQUES_DATOS * SIZE_BLOQUE, fich);

    /* Vacía los buffers de stdio hacia el archivo en disco */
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

    /* Busca la entrada del fichero; si no existe, aborta sin modificar nada */
    entrada = BuscaFich(directorio, inodos, nombre);

    if (entrada == -1) {
        printf("ERROR: Fichero no encontrado\n");
        return 0;
    }

    /* Obtiene el inodo asociado para liberar tanto sus bloques como el propio inodo */
    numinodo = directorio[entrada].dir_inodo;

    inodo = &inodos->blq_inodos[numinodo];

    /* Libera cada bloque asignado en el bytemap, suma al contador y limpia el puntero */
    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {

        if (inodo->i_nbloque[i] == NULL_BLOQUE)
            continue;

        numbloque = inodo->i_nbloque[i];

        bytemaps->bmap_bloques[numbloque] = 0;
        superbloque->s_free_blocks_count++;

        inodo->i_nbloque[i] = NULL_BLOQUE;
    }

    /* Marca el inodo como libre y actualiza el contador del superbloque */
    bytemaps->bmap_inodos[numinodo] = 0;

    superbloque->s_free_inodes_count++;

    /* Resetea el tamaño del inodo liberado */
    inodo->size_fichero = 0;

    /* Borra el nombre y marca la entrada de directorio como disponible */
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

    /* Comprueba existencia del origen antes de reservar recursos */
    entradaorigen = BuscaFich(directorio, inodos, nombreorigen);

    if (entradaorigen == -1) {
        printf("ERROR: Fichero origen no encontrado\n");
        return 0;
    }

    /* Evita sobrescribir un destino que ya existe */
    if (BuscaFich(directorio, inodos, nombredestino) != -1) {
        printf("ERROR: El fichero destino ya existe\n");
        return 0;
    }

    /* Valida longitud máxima del nombre de destino */
    if (strlen(nombredestino) >= LEN_NFICH) {
        printf("ERROR: Nombre demasiado largo\n");
        return 0;
    }

    /* Busca la primera entrada libre en el directorio (saltando la 0) */
    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO) {
            entradalibre = i;
            break;
        }
    }

    /* Busca un inodo libre a partir del 3 (los primeros suelen estar reservados) */
    for (i = 3; i < MAX_INODOS; i++) {
        if (bytemaps->bmap_inodos[i] == 0) {
            inodolibre = i;
            break;
        }
    }

    /* Si falta entrada de directorio o inodo, no se puede crear la copia */
    if (entradalibre == -1 || inodolibre == -1) {
        printf("ERROR: No hay espacio para crear el fichero\n");
        return 0;
    }

    inodoorigen = &inodos->blq_inodos[
        directorio[entradaorigen].dir_inodo];

    /* Calcula cuántos bloques hacen falta redondeando hacia arriba */
    bloquesnecesarios =
        (inodoorigen->size_fichero + SIZE_BLOQUE - 1) / SIZE_BLOQUE;

    /* Cuenta bloques de datos libres en el bytemap antes de empezar a asignar */
    for (i = PRIM_BLOQUE_DATOS; i < MAX_BLOQUES_PARTICION; i++) {
        if (bytemaps->bmap_bloques[i] == 0)
            bloqueslibres++;
    }

    if (bloqueslibres < bloquesnecesarios) {
        printf("ERROR: No hay bloques de datos suficientes\n");
        return 0;
    }

    /* Inicializa el inodo destino con el tamaño del original y punteros vacíos */
    inododestino = &inodos->blq_inodos[inodolibre];

    inododestino->size_fichero = inodoorigen->size_fichero;

    for (i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        inododestino->i_nbloque[i] = NULL_BLOQUE;
    }

    /* Reserva el inodo destino en el bytemap y decrementa el contador libre */
    bytemaps->bmap_inodos[inodolibre] = 1;

    superbloque->s_free_inodes_count--;

    /* Reserva cada bloque libre necesario y copia el contenido desde el origen */
    for (i = 0; i < bloquesnecesarios; i++) {

        /* Localiza el siguiente bloque de datos libre */
        for (bloque = PRIM_BLOQUE_DATOS;
             bloque < MAX_BLOQUES_PARTICION; bloque++) {

            if (bytemaps->bmap_bloques[bloque] == 0)
                break;
        }

        /* Salvaguarda por si el bytemap y el conteo previo no coincidieran */
        if (bloque == MAX_BLOQUES_PARTICION) {
            printf("ERROR: No quedan bloques libres\n");
            return 0;
        }

        /* Marca el bloque como ocupado y actualiza el superbloque */
        inododestino->i_nbloque[i] = bloque;

        bytemaps->bmap_bloques[bloque] = 1;

        superbloque->s_free_blocks_count--;

        /* Traduce el bloque del origen a índice de memdatos y duplica los bytes */
        j = inodoorigen->i_nbloque[i] - PRIM_BLOQUE_DATOS;

        memcpy(memdatos[bloque - PRIM_BLOQUE_DATOS].dato,
               memdatos[j].dato,
               SIZE_BLOQUE);
    }

    /* Registra el nombre y el inodo de la copia en la entrada de directorio libre */
    strncpy(directorio[entradalibre].dir_nfich,
            nombredestino, LEN_NFICH - 1);

    directorio[entradalibre].dir_nfich[LEN_NFICH - 1] = '\0';

    directorio[entradalibre].dir_inodo = inodolibre;

    printf("Fichero copiado correctamente\n");

    return 1;
}