#include "catalog.h"
#include "receiver.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  Receiver r = {0};
  unsigned char x[792], bank[793] = {0};
  assert(fread(x, 1, 792, stdin) == 792);
  assert(!begin(&r, 1, 0, 793, CRC0));
  assert(!begin(&r, 1, 1, 792, CRC0));
  assert(begin(&r, 1, 32, 792, CRC0));
  assert(!feed(&r, bank, 1, x[0]));
  for (unsigned epoch = 2; epoch <= 8; epoch++) {
    assert(begin(&r, epoch, 64, 792, CRC0));
    for (unsigned i = 0; i < 792; i++) {
      if (epoch == 2 && i == 64)
        break;
      assert(feed(&r, bank, i, x[i] ^ (epoch == 3 && i == 790)));
    }
    if (epoch == 4)
      assert(!feed(&r, bank, 792, 1));
    assert(seal(&r) == (epoch > 4));
    assert(grant(&r, epoch - (epoch == 5), 64 + (epoch == 6)) == (epoch >= 7));
    if (epoch < 7)
      assert(r.phase == MUTED);
  }
  assert(!begin(&r, 8, 64, 792, CRC0) && bank[792] == 0);
}
