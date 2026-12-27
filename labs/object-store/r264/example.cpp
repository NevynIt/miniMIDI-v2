// Desktop integration fixture. All filesystem operations run outside PB.
#include "file238.h"
#include "project.hpp"
#include "vfs264.h"
#include <cassert>
#include <cstdio>
#include <cstring>
alignas(64) static mm_cell cells[4];
static st_store hal;
static vf_volume volume;
static unsigned char original[83024], edit[83024], copy[83024];
static FILE *scratch;
// Drive separate turns in this test only. A live caller returns on BUSY.
static void finish(vf_ticket ticket, uint32_t offset, uint32_t length) {
  for (unsigned turn = 0; turn < 8; turn++) {
    aq_range result;
    auto status = vf_collect(&volume, ticket, &result);
    if (status == VF_READY) {
      assert(result.offset == offset && result.length == length);
      return;
    }
    assert(status == VF_BUSY && !result.data);
    st_step(&hal);
    st_worker(&hal, st_stdio, scratch);
  }
  assert(false);
}
static void transfer(vf_handle h, bool writing) {
  vf_extent e;
  assert(vf_stat(&volume, h, &e) == VF_OK && e.length == sizeof copy);
  for (uint32_t pos = 0; pos < e.length;) {
    const auto n = e.length - pos > ST_LIMIT ? ST_LIMIT : e.length - pos;
    vf_ticket ticket;
    auto op = writing ? vf_write : vf_read;
    assert(op(&volume, h, pos, (writing ? edit : copy) + pos, n, n, &ticket) ==
           VF_ACCEPTED);
    finish(ticket, pos, n);
    pos += n;
  }
}
int main() {
  FILE *src = fopen("fixtures/Night.mmp", "rb");
  assert(src && fread(original, 1, sizeof original, src) == sizeof original &&
         !fclose(src));
  mm161::Project project;
  assert(project.open(original, sizeof original) == mm161::Status::ok);
  mm161::Builder builder(edit, sizeof edit, 2);
  for (unsigned i = 0; i < project.count(); i++) {
    auto name = project.at(i)->name;
    if (!strcmp(name, "part.bin")) {
      unsigned char notes[] = {60, 60, 67, 72};
      assert(builder.add(name, notes, sizeof notes));
    } else
      assert(builder.copy(project, name));
  }
  assert(builder.finish() == sizeof edit &&
         memcmp(original, edit, sizeof edit));
  scratch = tmpfile();
  assert(scratch &&
         fwrite(original, 1, sizeof original, scratch) == sizeof original);
  mm_arena arena;
  assert(mm_init(&arena, cells, 4) && st_init(&hal, &arena));
  assert(st_mount(&hal, ST_FILE, nullptr, 2 * sizeof original, true) &&
         vf_init(&volume, &hal));
  const char *path = "Shows/Night.mmp";
  assert(
      vf_define(&volume, path, 0, sizeof original, sizeof original, true, 0));
  vf_handle first, writer, fresh;
  assert(vf_open(&volume, path, 0, &first) == VF_OK);
  assert(vf_open(&volume, path, sizeof edit, &writer) == VF_OK);
  transfer(writer, true);
  vf_ticket ticket;
  assert(vf_replace(&volume, writer, &ticket) == VF_ACCEPTED);
  finish(ticket, 0, 0);
  assert(vf_open(&volume, path, 0, &fresh) == VF_OK);
  transfer(first, false);
  assert(!memcmp(copy, original, sizeof copy));
  transfer(fresh, false);
  assert(!memcmp(copy, edit, sizeof copy));
  mm161::Project check;
  assert(check.open(copy, sizeof copy) == mm161::Status::ok &&
         check.version() == 2);
  unsigned char key;
  assert(check.read("part.bin", 2, &key, 1) && key == 67);
  assert(vf_close(&volume, first) == VF_OK &&
         vf_close(&volume, fresh) == VF_OK &&
         vf_close(&volume, writer) == VF_OK);
  st_remove(&hal);
  assert(!fclose(scratch));
  puts("PASS C++ R161 Night.mmp 83024 bytes, 41 writes + flush + 82 reads, "
       "old/new exact, revision 2 key 67");
}
