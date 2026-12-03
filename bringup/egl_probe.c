/* Controlled offscreen GLES2 test; never changes advertised APIs. */
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <unistd.h>

static void framebuffer_layout(void)
{
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo f;
    int fd = open("/dev/graphics/fb0", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return;
    if (!ioctl(fd, FBIOGET_VSCREENINFO, &v) &&
            !ioctl(fd, FBIOGET_FSCREENINFO, &f)) {
        printf("FB %ux%u bpp=%u pitch=%u DMA=0x%lx bytes=%u "
               "R=%u:%u G=%u:%u B=%u:%u A=%u:%u\n",
               v.xres, v.yres, v.bits_per_pixel, f.line_length,
               f.smem_start, f.smem_len,
               v.red.offset, v.red.length, v.green.offset, v.green.length,
               v.blue.offset, v.blue.length, v.transp.offset, v.transp.length);
    }
    close(fd);
}

static GLuint shader(GLenum type, const char *source)
{
    GLuint s = glCreateShader(type);
    GLint ok = 0;
    char log[1024] = {0};
    if (!s)
        return 0;
    glShaderSource(s, 1, &source, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (ok) return s;
    glGetShaderInfoLog(s, sizeof(log), NULL, log);
    fprintf(stderr, "shader compilation failed: %s\n", log);
    glDeleteShader(s);
    return 0;
}

static int color_transform_probe(GLuint vertex)
{
    const GLfloat identity[16] = {
        1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1
    };
    const GLfloat night[16] = {
        1,0,0,0, 0,.88933593f,0,0, 0,0,.78475237f,0, 0,0,0,1
    };
    const GLfloat *matrices[] = {identity, night};
    const int expected[2][3] = {{64,128,191}, {64,113,150}};
    GLuint fragment = shader(GL_FRAGMENT_SHADER,
        "precision mediump float;uniform mat4 colorMatrix;"
        "void main(){vec4 c=vec4(.25,.5,.75,1.);"
        "vec4 t=colorMatrix*vec4(c.rgb,1.);gl_FragColor=vec4(t.rgb,c.a);}");
    GLuint program = 0;
    GLint linked = 0, location;
    int result = 1;
    if (!fragment)
        return 1;
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glBindAttribLocation(program, 0, "p");
    glLinkProgram(program);
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked)
        goto done;
    glUseProgram(program);
    location = glGetUniformLocation(program, "colorMatrix");
    if (location < 0)
        goto done;
    for (int test = 0; test < 2; test++) {
        GLubyte pixels[16] = {0};
        glUniformMatrix4fv(location, 1, GL_FALSE, matrices[test]);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glReadPixels(0, 0, 2, 2, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        printf("Color matrix %s: %u %u %u %u\n",
               test ? "night" : "identity",
               pixels[0], pixels[1], pixels[2], pixels[3]);
        if (glGetError() != GL_NO_ERROR)
            goto done;
        for (int pixel = 0; pixel < 4; pixel++) {
            for (int channel = 0; channel < 3; channel++) {
                int value = pixels[4 * pixel + channel];
                if (value < expected[test][channel] - 2 ||
                        value > expected[test][channel] + 2)
                    goto done;
            }
            if (pixels[4 * pixel + 3] != 255)
                goto done;
        }
    }
    result = 0;
done:
    if (program)
        glDeleteProgram(program);
    glDeleteShader(fragment);
    return result;
}

int main(void)
{
    framebuffer_layout();
    EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    EGLConfig cfg;
    EGLContext ctx = EGL_NO_CONTEXT;
    EGLSurface surf = EGL_NO_SURFACE;
    EGLint count, major, minor;
    const EGLint attrs[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE
    };
    const EGLint size[] = {EGL_WIDTH, 2, EGL_HEIGHT, 2, EGL_NONE};
    const EGLint context[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    const GLfloat vertices[] = {-1, -1, 3, -1, -1, 3};
    GLuint vs = 0, fs = 0, program = 0;
    GLint linked = 0;
    GLubyte pixel[4] = {0};
    int result = 1;
    const char *renderer;
    const char *vendor;
    const char *stage = "EGL initialization";

    if (!eglInitialize(d, &major, &minor)) goto done;
    printf("EGL %d.%d vendor=%s\n", major, minor, eglQueryString(d, EGL_VENDOR));
    if (!eglGetConfigs(d, NULL, 0, &count) || count <= 0)
        goto done;
    printf("EGLConfig count: %d\n", count);
    stage = "pbuffer configuration/context";
    if (!eglBindAPI(EGL_OPENGL_ES_API) ||
        !eglChooseConfig(d, attrs, &cfg, 1, &count) || count != 1) goto done;
    surf = eglCreatePbufferSurface(d, cfg, size);
    ctx = eglCreateContext(d, cfg, EGL_NO_CONTEXT, context);
    if (surf == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT ||
        !eglMakeCurrent(d, surf, surf, ctx)) goto done;
    renderer = (const char *)glGetString(GL_RENDERER);
    vendor = (const char *)glGetString(GL_VENDOR);
    printf("GL vendor=%s renderer=%s version=%s\nextensions=%s\n",
           glGetString(GL_VENDOR), renderer, glGetString(GL_VERSION),
           glGetString(GL_EXTENSIONS));
    if (!vendor || !strstr(vendor, "Vivante") ||
        !renderer || !strstr(renderer, "GC1000") ||
        strstr(renderer, "PixelFlinger") ||
        strstr(renderer, "llvmpipe") || strstr(renderer, "SwiftShader")) {
        fprintf(stderr, "No hardware renderer established\n");
        goto done;
    }
    stage = "shader compilation/link";
    vs = shader(GL_VERTEX_SHADER,
                "attribute vec2 p;void main(){gl_Position=vec4(p,0.,1.);}");
    fs = shader(GL_FRAGMENT_SHADER,
                "precision mediump float;void main(){gl_FragColor=vec4(.25,.5,.75,1.);}");
    if (!vs || !fs) goto done;
    program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glBindAttribLocation(program, 0, "p");
    glLinkProgram(program);
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) goto done;
    stage = "draw/readback";
    glUseProgram(program);
    glViewport(0, 0, 2, 2);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, vertices);
    glEnableVertexAttribArray(0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    printf("Readback: %u %u %u %u\n", pixel[0], pixel[1], pixel[2], pixel[3]);
    if (glGetError() != GL_NO_ERROR || pixel[0] < 62 || pixel[0] > 66 ||
        pixel[1] < 126 || pixel[1] > 130 || pixel[2] < 189 || pixel[2] > 193)
        goto done;
    stage = "color-transform shader/readback";
    if (color_transform_probe(vs))
        goto done;
    puts("PASS: GC1000 offscreen shaders and color matrices; not scanout/fence validation.");
    result = 0;
done:
    if (result) fprintf(stderr, "FAIL: %s, EGL error 0x%x, GL error 0x%x\n",
                        stage, eglGetError(), glGetError());
    if (program) glDeleteProgram(program);
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (ctx != EGL_NO_CONTEXT) eglDestroyContext(d, ctx);
    if (surf != EGL_NO_SURFACE) eglDestroySurface(d, surf);
    eglTerminate(d);
    return result;
}
