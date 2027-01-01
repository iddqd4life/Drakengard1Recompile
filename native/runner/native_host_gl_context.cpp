// Shared host OpenGL context service. No GS framebuffer/packet/raster code.
// This sole implementation owns the platform context/thread lifetime; both
// native consumers and transitional diagnostics call its public interface.
#ifdef _WIN32
#include "gs_gpu_wgl.h"
#else
#include "gs_gpu_glx.h"
#endif
