// GS renderer (src/host/gs_renderer.cpp): draws the GS back end's last frame and presents it.
#pragma once
void GsRendererFrame();
// The light flares' test: hands the GS back end (hal::GsReadbackDrawn) the newest one the GPU is through with; never waits. Any thread
void RendererLampCollect();
// The targets' whole-number scale: render_scale, or for native the window's picture width over 640 (1 to 8)
unsigned GsRendererScale();
