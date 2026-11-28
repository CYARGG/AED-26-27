#include "route.h"
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

/* um passo da rota: vai de "from" para "to" */
typedef struct {
  int from;
  int to;
  double distance;
} step;

struct route {
  step *steps;
  int number_steps;
  double transition_cost;
};

/* Estado da procura. A ligação i da Task5 vai de mst_get_start(i) (cidade de
 * menor índice) para mst_get_ending(i); "reversed" quer dizer o sentido
 * contrário. */
typedef struct {
  const mst *tree;
  const position *coordinates;
  int start;            /* cidade de partida e de chegada */
  int number_links;     /* ligações da Task5 */
  bool *used;           /* used[i]: a ligação i já está na rota atual */
  int *order;           /* order[k]: k-ésima ligação da rota atual */
  bool *reversed;       /* reversed[k]: sentido da k-ésima ligação */
  int *best_order;      /* melhor rota encontrada até agora */
  bool *best_reversed;
  double best_cost;
} search;

static double distance(const position *coordinates, int a, int b) {
  return sqrt(squared_distance(coordinates[a], coordinates[b]));
}

static int link_from(const search *s, int link, bool reversed) {
  return reversed ? mst_get_ending(s->tree, link) : mst_get_start(s->tree, link);
}

static int link_to(const search *s, int link, bool reversed) {
  return reversed ? mst_get_start(s->tree, link) : mst_get_ending(s->tree, link);
}

/* Backtracking: experimenta todas as ordens e sentidos das ligações.
 * "here" é onde a equipa está, "done" quantas ligações já fez e "cost" a soma
 * das transições até aqui. As ligações são testadas pela ordem da Task5 e
 * primeiro no sentido menor -> maior; em caso de empate fica a primeira rota
 * encontrada (só se troca com "<"), tal como na solução do professor. */
static void explore(search *s, int here, int done, double cost) {
  if (cost >= s->best_cost) /* já não consegue ser melhor: desiste */
    return;

  if (done == s->number_links) { /* falta só voltar à partida */
    double total = cost + distance(s->coordinates, here, s->start);
    if (total < s->best_cost) {
      s->best_cost = total;
      for (int k = 0; k < done; k++) {
        s->best_order[k] = s->order[k];
        s->best_reversed[k] = s->reversed[k];
      }
    }
    return;
  }

  for (int link = 0; link < s->number_links; link++) {
    if (s->used[link])
      continue;
    s->used[link] = true;
    s->order[done] = link;

    for (int r = 0; r <= 1; r++) {
      bool reversed = (r == 1);
      int from = link_from(s, link, reversed);
      int to = link_to(s, link, reversed);
      s->reversed[done] = reversed;
      explore(s, to, done + 1,
              cost + distance(s->coordinates, here, from));
    }
    s->used[link] = false;
  }
}

static void add_step(route *path, const position *coordinates, int from,
                     int to) {
  step *new_step = &path->steps[path->number_steps++];
  new_step->from = from;
  new_step->to = to;
  new_step->distance = distance(coordinates, from, to);
}

/* passa a melhor ordem para a lista de passos: antes de cada ligação entra
 * uma transição se a equipa não estiver já no início dela, e no fim volta à
 * partida */
static void build_steps(route *path, const search *s) {
  int here = s->start;

  for (int k = 0; k < s->number_links; k++) {
    int from = link_from(s, s->best_order[k], s->best_reversed[k]);
    int to = link_to(s, s->best_order[k], s->best_reversed[k]);
    if (from != here)
      add_step(path, s->coordinates, here, from); /* transição */
    add_step(path, s->coordinates, from, to);     /* ligação */
    here = to;
  }
  if (here != s->start)
    add_step(path, s->coordinates, here, s->start); /* regresso */
}

route *route_find(const mst *tree, const position *coordinates, int start) {
  int number_links = mst_get_count(tree);
  search s = {tree, coordinates, start, number_links, NULL, NULL, NULL, NULL,
              NULL, INFINITY};

  route *path = malloc(sizeof(route));
  if (path == NULL)
    return NULL;
  /* cada ligação pode precisar de uma transição antes, mais o regresso */
  path->steps = malloc((2 * number_links + 1) * sizeof(step));
  path->number_steps = 0;
  path->transition_cost = 0;

  /* +1 para nunca pedir malloc(0) quando não há ligações */
  s.used = calloc(number_links + 1, sizeof(bool));
  s.order = malloc((number_links + 1) * sizeof(int));
  s.reversed = malloc((number_links + 1) * sizeof(bool));
  s.best_order = malloc((number_links + 1) * sizeof(int));
  s.best_reversed = malloc((number_links + 1) * sizeof(bool));

  if (path->steps == NULL || s.used == NULL || s.order == NULL ||
      s.reversed == NULL || s.best_order == NULL || s.best_reversed == NULL) {
    route_cleanup(path);
    path = NULL;
  } else if (number_links > 0) {
    explore(&s, start, 0, 0.0);
    path->transition_cost = s.best_cost;
    build_steps(path, &s);
  }

  free(s.used);
  free(s.order);
  free(s.reversed);
  free(s.best_order);
  free(s.best_reversed);
  return path;
}

void route_cleanup(route *path) {
  if (path == NULL)
    return;
  free(path->steps);
  free(path);
}

double route_get_transition_cost(const route *path) {
  return path->transition_cost;
}

int route_get_count(const route *path) { return path->number_steps; }

int route_get_from(const route *path, int i) { return path->steps[i].from; }

int route_get_to(const route *path, int i) { return path->steps[i].to; }

double route_get_distance(const route *path, int i) {
  return path->steps[i].distance;
}
