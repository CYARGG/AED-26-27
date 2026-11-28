#ifndef ROUTE_H
#define ROUTE_H
#include "mst.h"
#include "position.h"

/* Rota de restauro (Task6): a equipa sai da cidade de partida, percorre todas
 * as ligações da Task5 (cada uma num dos dois sentidos) e volta à partida.
 * Entre ligações faz "transições" em linha reta. Procura-se a ordem e o
 * sentido das ligações que dão a menor soma das transições. */

typedef struct route route;

/* devolve NULL se faltar memória */
route *route_find(const mst *tree, const position *coordinates, int start);

void route_cleanup(route *path);

/* soma das transições (não inclui o cabo das ligações) */
double route_get_transition_cost(const route *path);

/* passos pela ordem em que são percorridos (ligações e transições),
 * índices de 0 a count-1 */
int route_get_count(const route *path);

int route_get_from(const route *path, int i);

int route_get_to(const route *path, int i);

double route_get_distance(const route *path, int i);
#endif
