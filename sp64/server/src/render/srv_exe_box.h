// srv_exe_box.h - VP64 ticket 5109: the server's side of the EXE's modal boxes. Header only.
//
// The scene attaches the main section's box block (Scene::attach, srv_render_scene.cpp) and detaches it with the section;
// the fog's own clock (srv_fow_scene.cpp, ticket 0429) reads it through VpExeBoxPause (vp_exe_box.h) and leaves out the
// time the EXE spent answering a box: a box stops the EXE's main thread, so it reads nothing and the instal wait would
// otherwise count on and end the game at its bound.
#pragma once
#include <windows.h>
#include "vp_exe_box.h"

namespace srvbox
{
inline const VPShellExeBox*& BlockRef() { static const VPShellExeBox* p = NULL; return p; }
inline void Attach(const VPShellExeBox* b) { BlockRef() = b; }
inline void Detach() { BlockRef() = NULL; }
inline const VPShellExeBox* Block() { return BlockRef(); }

// QPC -> ms (the fog's clock scale is QpcToMs; one frequency per process)
inline double MsPerTick()
{
	static double s_ms = -1;
	if (s_ms < 0)
	{
		LARGE_INTEGER f;
		s_ms = (QueryPerformanceFrequency(&f) && f.QuadPart) ? 1000.0 / (double)f.QuadPart : 0.0;
	}
	return s_ms;
}
}  // namespace srvbox
