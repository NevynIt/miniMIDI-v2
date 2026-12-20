// Fixed rehearsal desk in the *same* engine as the normal Studio performances.
// Control entry for the offline integration test and link map. Enter/leave
// with audio stopped. Stage and arm while rendering.
namespace {
std::unique_ptr<r18::Live> rehearsal;
r18::Output liveBus;
uint32_t editFrame;
// Core 0 serializes uploads. The decoder and install frames together exceed
// the default control stack. Use Studio's existing 24 KiB workspace.
struct Request {
  unsigned mask;
  const band::Transfer *a, *x;
  const char *error;
} request;
bool validateInWorkspace() {
  request.error = rehearsal->stage(request.mask, request.a, request.x);
  return true;
}
} // namespace
extern "C" const char *mm_r18_control(unsigned op, unsigned at, unsigned how, unsigned mask,
                                      const band::Transfer *a, const band::Transfer *x) {
  if (op == 0) {
    rehearsal.reset();
    return nullptr;
  }
  if (op == 1) {
    if (rehearsal || rack.parts.size() != 6 || !band::custom.loaded())
      return "Choose Glass Tide and X";
    editFrame = at;
    rehearsal = std::make_unique<r18::Live>(rack, band::custom, band::ids[0], band::ids[3]);
    // The test fixture isolates Synth A -> left, Synth A -> X -> right.
    auto &d = studio::cfg.desk;
    d = studio::Desk{};
    d.master = 100;
    std::fill_n(d.audio, 7, 0u);
    d.audio[2] = 5;
    d.audio[5] = 2;
    d.buses[0] = 4;
    d.buses[1] = 127;
    studio::publish();
    return nullptr;
  }
  if (!rehearsal)
    return "Enter the rehearsal first";
  if (op == 2) {
    if (studio::locked())
      return "Project transfer in progress";
    request = {mask, a, x, nullptr};
    bool ok = studio::runBig(validateInWorkspace);
    auto error = request.error;
    request = {};
    return ok ? error : "Control stack unavailable";
  }
  if (op != 3 && op != 4)
    return "Unknown operation";
  return rehearsal->arm(at, r18::Policy(how), op == 4);
}

#if defined(MM_R18_SESSION) || defined(MM_STUDIO_SIM)
#include "commands.inc"
#endif
