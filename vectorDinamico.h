#ifndef VECTORDINAMICO_H_INCLUDED
#define VECTORDINAMICO_H_INCLUDED
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ERROR 0
#define EXITO 1

typedef struct
{
    void * info;
    size_t tamInfo;
    size_t capMax;
    size_t cantActual;
}ArrayDinamico;

int crearVector(ArrayDinamico* vec, size_t tamInfo, size_t capInicial);
int agregarVector(ArrayDinamico * vec, const void * nuevo);
//eliminan el elemento al leerlo
int sacarVector(ArrayDinamico* vec, void * buscado);
int sacarPosVector(ArrayDinamico * vec, size_t pos, void * buscado);
//estos solo leen
int leerVector(ArrayDinamico* vec, void * buscado);
int leerPosVector(ArrayDinamico * vec, size_t pos, void * buscado);
void destruirVector(ArrayDinamico * vec);
int getSize(ArrayDinamico * vec);
#endif // VECTORDINAMICO_H_INCLUDED
