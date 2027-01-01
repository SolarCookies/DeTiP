#pragma once

// rendermanager_thread_pinata, native: the render thread's loop and its mail, declared without the render manager's
// types, for the callers that cannot include rendermanager.h (the hooks, which include scene's own screen mask manager
// struct). rendermanager.h declares them too.

namespace detip::native::rendermanager {

void renderWorkerThreadLoop();
void rendermanagerThreadPinataCheckPostbox();

}  // namespace detip::native::rendermanager
