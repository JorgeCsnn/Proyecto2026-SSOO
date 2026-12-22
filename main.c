#include <stdio.h>
#include <string.h>
#include "cabeceras.h"

int main()
{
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

    printf("Particion leida correctamente\n");
    fclose(fent);
    return 0;
}