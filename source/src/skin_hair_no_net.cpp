// skin_hair_no_net.cpp - build MODMEE_SKIN_HAIR_ONLY: stands where gtafits_net.cpp and models/net_windows.cpp stand in
// the editor. The editor's pages that ask for something online are never opened in this build, and the DLL has no code
// that connects anywhere.
#include "gtafits.hpp"
#include "models/inside.hpp"

namespace gtafits {
bool start(Job) { return false; }
bool poll(Result&) { return false; }
void cancel() {}
}
namespace mgs::models::inside {
void run(Task& task, const Ask&) { task.end(false, "Not in this build."); }
}
