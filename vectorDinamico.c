#include "vectorDinamico.h"
static int redimensionarSiEsNecesario(ArrayDinamico* vec);
int crearVector(ArrayDinamico* vec, size_t tamInfo, size_t capInicial)
{
    if(capInicial == 0)
        return ERROR;
    vec->capMax = capInicial;
    vec->tamInfo = tamInfo;
    vec->cantActual = 0;
    vec->info = malloc(capInicial * tamInfo);
    if(!vec->info)
        return ERROR;
    return EXITO;
}
int agregarVector(ArrayDinamico * vec, const void * nuevo)
{
    if(!redimensionarSiEsNecesario(vec))
        return ERROR;
    memcpy(vec->info + vec->cantActual * vec->tamInfo, nuevo, vec->tamInfo);
    vec->cantActual++;
    return EXITO;
}
//eliminan el elemento al leerlo
int sacarVector(ArrayDinamico* vec, void * buscado)
{
    //recorrer todos hasta encontrar pos
    int i = 0;
    while(i < vec->cantActual)
    {
        if(memcmp(vec->info + i * vec->tamInfo, buscado, vec->tamInfo) == 0)
            break; //i queda con el valor con el que lo encontro
        i++;
    }
    if(i == vec->cantActual) //no lo encontro
        return ERROR;

    memcpy(buscado, vec->info + i * vec->tamInfo, vec->tamInfo); //copiar info para sacarlo
    //como aca no importa el orden ya que son sockets, si elimino uno para no mover todos solo voy a copiar el ultimo en su posicion (si el que se quiere sacar no es el ultimo)
    if(i == vec->cantActual - 1) //si es el ultimo
    {
        vec->cantActual--; //solo lo piso con el proximo y hago como que no existe
        return EXITO;
    }
    //si no es el ultimo, copio el ultimo a su posicion y borro el ultimo original
    memcpy(vec->info + i * vec->tamInfo, vec->info + (vec->cantActual-1) * vec->tamInfo, vec->tamInfo);
    vec->cantActual--;
    return EXITO;
}
int sacarPosVector(ArrayDinamico * vec, size_t pos, void * buscado)
{
    if(pos >= vec->cantActual)
        return ERROR;
    //copiar info
    memcpy(buscado, vec->info + pos * vec->tamInfo, vec->tamInfo);
    if(pos == vec->cantActual - 1) //si es el ultimo
    {
        vec->cantActual--; //solo lo piso con el proximo y hago como que no existe
        return EXITO;
    }
    //si no es el ultimo, copio el ultimo a su posicion y borro el ultimo original
    memcpy(vec->info + pos * vec->tamInfo, vec->info + (vec->cantActual-1) * vec->tamInfo, vec->tamInfo);
    vec->cantActual--;
    return EXITO;
}
//estos solo leen
int leerVector(ArrayDinamico* vec, void * buscado)
{
    //igual que sacar pero sin el borrado final
    //recorrer todos hasta encontrar pos
    int i = 0;
    while(i < vec->cantActual)
    {
        if(memcmp(vec->info + i * vec->tamInfo, buscado, vec->tamInfo) == 0)
            break; //i queda con el valor con el que lo encontro
        i++;
    }
    if(i == vec->cantActual) //no lo encontro
        return ERROR;

    memcpy(buscado, vec->info + i * vec->tamInfo, vec->tamInfo); //copiar info para sacarlo
    return EXITO;
}
int leerPosVector(ArrayDinamico * vec, size_t pos, void * buscado)
{
    if(pos >= vec->cantActual)
        return ERROR;
    //copiar info
    memcpy(buscado, vec->info + pos * vec->tamInfo, vec->tamInfo);
    return EXITO;
}

static int redimensionarSiEsNecesario(ArrayDinamico* vec)
{
    if(vec->cantActual != vec->capMax)
        return EXITO;
    void * nuevaInfo = realloc(vec->info, (int)(vec->capMax * 1.5));
    if(!nuevaInfo)
        return ERROR;
    vec->info = nuevaInfo;
    vec->capMax = (int)(vec->capMax * 1.5);
    return EXITO;
}

void destruirVector(ArrayDinamico * vec)
{
    if(vec->info)
    {
        free(vec->info);
        vec->info = NULL;
    }
    vec->capMax = 0;
    vec->tamInfo = 0;
    vec->cantActual = 0;
}
int getSize(ArrayDinamico * vec)
{
    return vec->cantActual;
}

int getPos(ArrayDinamico * vec, void * buscado, cmp comparar)
{
    for(int i = 0; i< vec->cantActual; i++)
    {
        if(comparar(vec->info + vec->tamInfo * i, buscado) == 0)
            return i;
    }
    return -1; //no lo encontro
}

int pisarPos(ArrayDinamico * vec, size_t pos, void * nuevo)
{
    if(pos < 0 || pos >= vec->cantActual)
        return 0;
    if(!vec->tamInfo)
        return 0;
    memcpy(vec->info + pos * vec->tamInfo, nuevo, vec->tamInfo);
    return 1;
}

