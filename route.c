#include "route.h"
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

/* com mais ligações do que isto a memória (2^k * 2k doubles) fica grande
 * demais: com 16 são 16 MB. Acima disto a procura funciona na mesma, só que
 * sem a memória dos estados */
#define MEMO_MAX_LINKS 16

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

/* Pontos da rota, numerados para usar uma tabela de distâncias:
 *   ponto 0         = cidade de partida
 *   ponto 1 + 2*i   = cidade de menor índice da ligação i (mst_get_start)
 *   ponto 2 + 2*i   = cidade de maior índice da ligação i (mst_get_ending)
 * Percorrer a ligação i no sentido normal é ir de 1+2i para 2+2i;
 * "reversed" é o contrário. */
typedef struct {
  int number_links;     /* k = ligações da Task5 */
  int number_points;    /* 2k + 1 */
  int *city;            /* city[p]: cidade do ponto p */
  double *distance;     /* distance[p * number_points + q] */

  bool *used;           /* used[i]: a ligação i já está na rota atual */
  int *order;           /* order[d]: d-ésima ligação da rota atual */
  bool *reversed;       /* reversed[d]: sentido da d-ésima ligação */
  int *best_order;      /* melhor rota encontrada até agora */
  bool *best_reversed;
  double best_cost;

  /* cheapest[estado]: menor custo com que já se chegou a esse estado
   * (que ligações já estão feitas + qual foi a última e em que sentido).
   * NULL quando há mais de MEMO_MAX_LINKS ligações */
  double *cheapest;
} search;

static int entry_point(int link, bool reversed) {
  return reversed ? 2 + 2 * link : 1 + 2 * link;
}

static int exit_point(int link, bool reversed) {
  return reversed ? 1 + 2 * link : 2 + 2 * link;
}

static double dist(const search *s, int p, int q) {
  return s->distance[p * s->number_points + q];
}

/* Diz se já se chegou ao mesmo estado com um custo menor ou igual.
 * Se sim, tudo o que vem a seguir é igual ao que já foi testado, só que custa
 * pelo menos o mesmo, por isso nunca daria uma rota melhor ("<"): pode-se
 * saltar. Como somar o mesmo valor a dois custos mantém a ordem entre eles
 * (também com arredondamentos), a rota escolhida continua a ser a mesma. */
static bool seen_cheaper(search *s, unsigned long done_links, int link,
                         bool reversed, double cost) {
  if (s->cheapest == NULL)
    return false;
  long state = ((long)done_links * s->number_links + link) * 2 + reversed;
  if (cost >= s->cheapest[state])
    return true;
  s->cheapest[state] = cost;
  return false;
}

/* Backtracking: experimenta as ordens e sentidos das ligações.
 * "here" é o ponto onde a equipa está, "done" quantas ligações já fez,
 * "done_links" quais (um bit por ligação, só usado com a memória) e "cost" a
 * soma das transições até aqui. As ligações são testadas pela ordem da Task5 e
 * primeiro no sentido menor -> maior; em caso de empate fica a primeira rota
 * encontrada (só se troca com "<"), tal como na solução do professor. */
static void explore(search *s, int here, int done, unsigned long done_links,
                    double cost) {
  if (cost >= s->best_cost) /* já não consegue ser melhor: desiste */
    return;

  if (done == s->number_links) { /* falta só voltar à partida (ponto 0) */
    double total = cost + dist(s, here, 0);
    if (total < s->best_cost) {
      s->best_cost = total;
      for (int d = 0; d < done; d++) {
        s->best_order[d] = s->order[d];
        s->best_reversed[d] = s->reversed[d];
      }
    }
    return;
  }

  for (int link = 0; link < s->number_links; link++) {
    if (s->used[link])
      continue;
    s->used[link] = true;
    s->order[done] = link;
    unsigned long next_links =
        (s->cheapest != NULL) ? done_links | (1UL << link) : 0;

    for (int r = 0; r <= 1; r++) {
      bool reversed = (r == 1);
      double next_cost = cost + dist(s, here, entry_point(link, reversed));
      if (seen_cheaper(s, next_links, link, reversed, next_cost))
        continue;
      s->reversed[done] = reversed;
      explore(s, exit_point(link, reversed), done + 1, next_links, next_cost);
    }
    s->used[link] = false;
  }
}

static void add_step(route *path, const search *s, int p, int q) {
  step *new_step = &path->steps[path->number_steps++];
  new_step->from = s->city[p];
  new_step->to = s->city[q];
  new_step->distance = dist(s, p, q);
}

/* passa a melhor ordem para a lista de passos: antes de cada ligação entra
 * uma transição se a equipa não estiver já no início dela, e no fim volta à
 * partida */
static void build_steps(route *path, const search *s) {
  int here = 0;

  for (int d = 0; d < s->number_links; d++) {
    int from = entry_point(s->best_order[d], s->best_reversed[d]);
    int to = exit_point(s->best_order[d], s->best_reversed[d]);
    if (s->city[from] != s->city[here])
      add_step(path, s, here, from); /* transição */
    add_step(path, s, from, to);     /* ligação */
    here = to;
  }
  if (s->city[here] != s->city[0])
    add_step(path, s, here, 0); /* regresso */
}

/* preenche city[] e a tabela de distâncias (cada sqrt é feita uma só vez) */
static void fill_points(search *s, const mst *tree, const position *coordinates,
                        int start) {
  s->city[0] = start;
  for (int i = 0; i < s->number_links; i++) {
    s->city[1 + 2 * i] = mst_get_start(tree, i);
    s->city[2 + 2 * i] = mst_get_ending(tree, i);
  }
  for (int p = 0; p < s->number_points; p++) {
    for (int q = 0; q < s->number_points; q++) {
      s->distance[p * s->number_points + q] = sqrt(squared_distance(
          coordinates[s->city[p]], coordinates[s->city[q]]));
    }
  }
}

route *route_find(const mst *tree, const position *coordinates, int start) {
  int k = mst_get_count(tree);
  int n = 2 * k + 1;
  search s = {k, n, NULL, NULL, NULL, NULL, NULL, NULL, NULL, INFINITY, NULL};

  route *path = malloc(sizeof(route));
  if (path == NULL)
    return NULL;
  /* cada ligação pode precisar de uma transição antes, mais o regresso */
  path->steps = malloc(n * sizeof(step));
  path->number_steps = 0;
  path->transition_cost = 0;

  s.city = malloc(n * sizeof(int));
  s.distance = malloc((long)n * n * sizeof(double));
  /* +1 para nunca pedir malloc(0) quando não há ligações */
  s.used = calloc(k + 1, sizeof(bool));
  s.order = malloc((k + 1) * sizeof(int));
  s.reversed = malloc((k + 1) * sizeof(bool));
  s.best_order = malloc((k + 1) * sizeof(int));
  s.best_reversed = malloc((k + 1) * sizeof(bool));

  bool ok = path->steps != NULL && s.city != NULL && s.distance != NULL &&
            s.used != NULL && s.order != NULL && s.reversed != NULL &&
            s.best_order != NULL && s.best_reversed != NULL;

  if (ok && k > 0 && k <= MEMO_MAX_LINKS) {
    long states = (1L << k) * k * 2;
    s.cheapest = malloc(states * sizeof(double));
    if (s.cheapest == NULL)
      ok = false;
    for (long i = 0; ok && i < states; i++)
      s.cheapest[i] = INFINITY;
  }

  if (!ok) {
    route_cleanup(path);
    path = NULL;
  } else if (k > 0) {
    fill_points(&s, tree, coordinates, start);
    explore(&s, 0, 0, 0, 0.0);
    path->transition_cost = s.best_cost;
    build_steps(path, &s);
  }

  free(s.city);
  free(s.distance);
  free(s.used);
  free(s.order);
  free(s.reversed);
  free(s.best_order);
  free(s.best_reversed);
  free(s.cheapest);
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
