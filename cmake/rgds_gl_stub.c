/* The ten OpenGL 1.x entry points tlk_sdl references by name (the OpenGL
 * presenter and --dump-window), as do-nothing functions for the RG DS Plus
 * build (scripts/build_rgds.sh links this in place of libOpenGL).
 *
 * BananaOS has OpenGL ES only, so a binary that needs libOpenGL.so would not
 * start there. With these, it has no OpenGL dependency. They are never
 * reached: creating the desktop OpenGL 3.3 context fails on the device (and
 * the packaged ini sets opengl = 0), so the player draws through SDL_Renderer. */
void glBindTexture(unsigned target, unsigned texture) { (void)target; (void)texture; }
void glClear(unsigned mask) { (void)mask; }
void glClearColor(float r, float g, float b, float a) { (void)r; (void)g; (void)b; (void)a; }
void glDeleteTextures(int n, const unsigned *textures) { (void)n; (void)textures; }
void glGenTextures(int n, unsigned *textures) { for (int i = 0; i < n; i++) textures[i] = 0; }
void glPixelStorei(unsigned pname, int param) { (void)pname; (void)param; }
void glReadPixels(int x, int y, int w, int h, unsigned format, unsigned type, void *pixels) {
    (void)x; (void)y; (void)w; (void)h; (void)format; (void)type; (void)pixels;
}
void glTexImage2D(unsigned target, int level, int internalformat, int w, int h, int border, unsigned format,
                  unsigned type, const void *pixels) {
    (void)target; (void)level; (void)internalformat; (void)w; (void)h; (void)border; (void)format; (void)type;
    (void)pixels;
}
void glTexParameteri(unsigned target, unsigned pname, int param) { (void)target; (void)pname; (void)param; }
void glViewport(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }
