#include "recovery.hpp"
using namespace recovery;
static Node nodes[3];
static Wire lanes[3][Ring];
volatile unsigned result;
int main() {
  for (unsigned i = 0; i < 3; i++) {
    nodes[i].board = Board(i);
    nodes[i].lost = C;
    for (unsigned k = 0; k < Hop; k++)
      nodes[i].prime(k, lanes[i][k]);
  }
  for (unsigned k = 0; k < Slots; k++)
    for (unsigned i = 0; i < 3; i++)
      nodes[i].process(k, lanes[(i + 1) % 3][k % Ring],
                       lanes[(i + 2) % 3][k % Ring],
                       lanes[i][(k + Hop) % Ring]);
  result = nodes[A].restored;
  for (;;) {
  }
}
