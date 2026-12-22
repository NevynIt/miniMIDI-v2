#include "player.hpp"
#include "vendor/r160/score.hpp"
namespace mm164 {
using Media = mm161::Status;
using TapeStatus = mm160::Status;
static constexpr const char *takes[] = {"current.r15", "parent.r15"};
static constexpr const char *sections[] = {"player.bin", "graph.pb", "keys.p85", "panel.apc",
                                           "song.bin",   "tape.bin", takes[0],   takes[1]};
bool Player::storage(void *p, bool write, uint32_t offset, Byte *d, unsigned size) {
  return !write && static_cast<Player *>(p)->project.source().read(offset, d, size);
}
bool Player::readPage(uint32_t id, uint32_t i, Byte *dst) {
  if (!id)
    return false;
  for (int j = 0; j < 2; j++)
    if (id == stored[j])
      return project.read(takes[j], i * 2048, dst, 2048);
  return host.pages.read && host.pages.read(host.pages.ctx, id, i, dst);
}
bool Player::readPage(void *p, uint32_t id, uint32_t i, Byte *dst) {
  return static_cast<Player *>(p)->readPage(id, i, dst);
}
bool Player::writePage(void *p, uint32_t id, uint32_t i, const Byte *src) {
  auto &x = *static_cast<Player *>(p);
  return id != x.stored[0] && id != x.stored[1] && x.host.pages.write &&
         x.host.pages.write(x.host.pages.ctx, id, i, src);
}
bool Player::syncPage(void *p, uint32_t id) {
  auto &h = static_cast<Player *>(p)->host.pages;
  return h.sync && h.sync(h.ctx, id);
}
bool Player::open(mm161::Source source) {
  if (frame() || project.version() || enabled || song.transport().playing || rack.demand().voices ||
      graph.held())
    return fail("use a fresh player");
  auto status = project.open(source);
  if (status != Media::ok)
    return fail(mm161::reason(status));
  auto get = [&](const char *name, void *p, unsigned n) {
    auto e = project.find(name);
    return e && e->size == n && project.read(name, 0, p, n);
  };
  if (!get("player.bin", &settings, sizeof settings) || memcmp(settings.magic, "M164", 4) ||
      settings.version != 1 || settings.send > 127 || settings.streams > 3 || settings.reserved)
    return fail("player.bin");
  if (!graphRead())
    return false;
  Byte mask = settings.streams;
  auto active = candidate.enabled;
  if ((active & (mask << 14)) != (mask << 14))
    return fail("stream routing");
  rack.disable(1);
  for (unsigned i = 1; i <= 16; i++) {
    auto &s = settings.slot[i - 1];
    if (mm159::validate(s.patch) != Status::ok || s.volume > 127 ||
        rack.configure(i, s.minimum, s.limit) != Status::ok)
      return fail("invalid assignment");
    if ((active & bit(i)) && !(i >= 15 && (mask & bit(i - 14)))) {
      if (report(rack.load(i, s.patch)) != Status::ok)
        return false;
      rack.send({frame(), Byte(i), 176, 7, s.volume});
    }
  }
  if (graph.apply(candidate) != Code::Ok)
    return fail("graph unavailable");
  Ticket link;
  if (graph.attach({Storage, r158::Read, r158::Path::File},
                   {this, nullptr, nullptr, nullptr, storage}, link) != Code::Ok)
    return fail("storage");
  if (!streams(mask))
    return false;
  if (!readSurfaces())
    return false;
  auto data = project.find("song.bin");
  unsigned pos = 0;
  if (!data ||
      !studio::score_io::load(song,
                              [&](void *p, unsigned n) {
                                bool ok = project.read("song.bin", pos, p, n);
                                pos += n;
                                return ok;
                              }) ||
      pos != data->size || !heads())
    return fail("song.bin");
  for (int i = 0; i < song.rows(); ++i) {
    mini::Row r;
    if (!song.row(i, r) || (r.event.midi.status & 15) || r.event.midi.source)
      return fail("non-neutral score");
  }
  mm160::Manifest m;
  if (!get("tape.bin", &m, sizeof m))
    return fail("tape.bin");
  for (int j = 0; j < 2; j++)
    stored[j] = mm160::detail::get(m.bytes + 12 + 4 * j);
  auto r = tape.restore(m);
  if (r != TapeStatus::ok)
    return fail(mm160::reason(r));
  mix();
  return good();
}
bool Player::graphRead() {
  Byte buf[r158::maxBytes];
  auto e = project.find("graph.pb");
  if (!e || e->size > sizeof buf || !project.read(e->name, 0, buf, e->size) ||
      r158::load(buf, e->size, candidate) != Code::Ok)
    return fail("graph.pb");
  return true;
}
bool Player::readSurfaces() {
  Byte buf[p85::maxBytes];
  p85::Profile staging;
  auto e = project.find("keys.p85");
  if (!e || e->size > sizeof buf || !project.read(e->name, 0, buf, e->size) ||
      !p85::load(staging, buf, e->size) || !piano.attach(0, staging))
    return fail("keys.p85");
  auto &snap = set.files[0];
  e = project.find("panel.apc");
  if (!e || e->size != sizeof snap || !project.read(e->name, 0, &snap, sizeof snap) ||
      !snap.valid())
    return fail("panel.apc");
  set.song = snap.song;
  for (auto s : columns)
    syncPatch(s);
  return true;
}
uint32_t Player::save(mm161::Sink sink, uint32_t generation) {
  if (generation <= project.version() || tape.pending() || song.transport().recorder >= 0 ||
      !heads()) {
    fail("finish recording and use a new generation");
    return 0;
  }
  mm161::Builder builder(sink, generation);
  Byte bytes[studio::score_io::maxBytes];
  static_assert(sizeof bytes >= p85::maxBytes && sizeof bytes >= r158::maxBytes &&
                sizeof bytes >= sizeof(live::Snapshot));
  if (!builder.add("player.bin", &settings, sizeof settings) ||
      !builder.add("graph.pb", bytes, r158::save(graph.patch(), bytes, sizeof bytes)) ||
      !builder.add("keys.p85", bytes, p85::save(piano.profile(), bytes, sizeof bytes)))
    return 0;
  live::Snapshot snap{};
  memcpy(snap.name, "CROSSING", 9);
  snap.song = set.song;
  snap.hash = snap.digest();
  if (!snap.valid() || !builder.add("panel.apc", &snap, sizeof snap))
    return 0;
  unsigned pos = 0;
  if (!studio::score_io::save(song,
                              [&](const void *p, unsigned n) {
                                if (n > sizeof bytes - pos)
                                  return false;
                                memcpy(bytes + pos, p, n);
                                pos += n;
                                return true;
                              }) ||
      !builder.add("song.bin", bytes, pos))
    return 0;
  mm160::Manifest m;
  if (tape.save(m) != TapeStatus::ok || !builder.add("tape.bin", m.bytes, 24))
    return 0;
  for (int i = 0; i < 2; i++) {
    auto id = i ? tape.previous() : tape.take();
    if (!id)
      continue;
    struct Reader {
      Player *p;
      Byte *cache;
      unsigned id, index;
    };
    Reader reader{this, bytes, id, UINT32_MAX};
    mm161::Source src{
        &reader, ((tape.frames() + 479) / 480) * 2048, 1, [](void *) -> uint32_t { return 1; },
        [](void *ctx, uint32_t off, Byte *dst, unsigned n) {
          auto &r = *static_cast<Reader *>(ctx);
          if (r.index != off / 2048 && !r.p->readPage(r.id, r.index = off / 2048, r.cache))
            return false;
          if (n > 2048 - off % 2048)
            return false;
          memcpy(dst, r.cache + off % 2048, n);
          return true;
        }};
    if (!builder.add(takes[i], src, 0, src.size))
      return 0;
  }
  for (unsigned i = 0; i < project.count(); i++) {
    auto name = project.at(i)->name;
    bool own = false;
    for (auto key : sections)
      own |= !strcmp(key, name);
    if (!own && !builder.copy(project, name))
      return 0;
  }
  auto n = builder.finish();
  if (!n)
    fail(mm161::reason(builder.status));
  return n;
}
} // namespace mm164
