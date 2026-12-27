// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
/* OpenGL over Zink: draws without a window and checks the pixels.
 *
 *   gl-test         OpenGL, core profile
 *   gl-test es      OpenGL ES 3.1
 *   gl-test caps    the version, the limits and what the next versions need
 *
 * The third line of the output must have "zink" in it: without a Vulkan driver
 * Mesa uses the CPU, and all of the tests pass there too.
 */
#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdio.h>
#include <string.h>

#define W 256
#define GREEN 0xff00ff00u
#define BLACK 0xff000000u
#define RED 0xff0000ffu

static int es, failed, passed;
static unsigned pixels[W * W];

static int has(const char *name)
{
	int n = 0;

	glGetIntegerv(GL_NUM_EXTENSIONS, &n);
	for (int i = 0; i < n; i++)
		if (!strcmp((const char *)glGetStringi(GL_EXTENSIONS, i), name))
			return 1;
	return 0;
}

static void result(const char *name, int ok, int got)
{
	const GLenum err = glGetError();

	ok = ok && !err;
	printf("%s %-20s %d", ok ? "PASS" : "FAIL", name, got);
	if (err)
		printf(", GL error 0x%x", err);
	printf("\n");
	fflush(stdout);
	if (ok)
		passed++;
	else
		failed++;
}

static void skip(const char *name, const char *why)
{
	printf("SKIP %-20s %s\n", name, why);
}

/* ---- helpers ---- */

static GLuint shader(GLenum type, const char *text)
{
	const char *const parts[] = {
		es ? "#version 310 es\n"
		     "precision highp float;\n"
		     "precision highp int;\n"
		     "precision highp image2D;\n"
		   : "#version 330\n"
		     "#extension GL_ARB_shader_storage_buffer_object : enable\n"
		     "#extension GL_ARB_shader_image_load_store : enable\n"
		     "#extension GL_ARB_shading_language_420pack : enable\n",
		!es && type == GL_COMPUTE_SHADER
			? "#extension GL_ARB_compute_shader : enable\n" : "",
		text,
	};
	const GLuint s = glCreateShader(type);
	GLint ok;

	glShaderSource(s, 3, parts, NULL);
	glCompileShader(s);
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[600];

		glGetShaderInfoLog(s, sizeof(log), NULL, log);
		printf("     compile: %s\n", log);
	}
	return s;
}

static GLuint finish_program(GLuint p)
{
	GLint ok;

	glLinkProgram(p);
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[600];

		glGetProgramInfoLog(p, sizeof(log), NULL, log);
		printf("     link: %s\n", log);
		return 0;
	}
	glUseProgram(p);
	return p;
}

static GLuint draw_program(const char *vs, const char *gs, const char *fs,
			   const char *captured)
{
	const GLuint p = glCreateProgram();

	glAttachShader(p, shader(GL_VERTEX_SHADER, vs));
	if (gs)
		glAttachShader(p, shader(GL_GEOMETRY_SHADER, gs));
	glAttachShader(p, shader(GL_FRAGMENT_SHADER, fs));
	if (captured)
		glTransformFeedbackVaryings(p, 1, &captured,
					    GL_INTERLEAVED_ATTRIBS);
	return finish_program(p);
}

static GLuint compute_program(const char *cs)
{
	const GLuint p = glCreateProgram();

	glAttachShader(p, shader(GL_COMPUTE_SHADER, cs));
	return finish_program(p);
}

/* Binds a new framebuffer, cleared to black. */
static GLuint target(GLenum format, int samples, GLuint *texture)
{
	GLuint fb, image;

	glGenFramebuffers(1, &fb);
	glBindFramebuffer(GL_FRAMEBUFFER, fb);
	if (samples) {
		glGenRenderbuffers(1, &image);
		glBindRenderbuffer(GL_RENDERBUFFER, image);
		glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples,
						 format, W, W);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
					  GL_RENDERBUFFER, image);
	} else {
		glGenTextures(1, &image);
		glBindTexture(GL_TEXTURE_2D, image);
		glTexStorage2D(GL_TEXTURE_2D, 1, format, W, W);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
				       GL_TEXTURE_2D, image, 0);
	}
	if (texture)
		*texture = image;
	glViewport(0, 0, W, W);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	return fb;
}

static int count(unsigned color)
{
	int n = 0;

	glReadPixels(0, 0, W, W, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	for (int i = 0; i < W * W; i++)
		n += pixels[i] == color;
	return n;
}

static void full_target(const char *name, unsigned color)
{
	const int n = count(color);

	result(name, n == W * W, n);
	if (n != W * W)
		printf("     pixel 0x%08x, expected 0x%08x\n", pixels[0], color);
}

/* ---- tests ---- */

#define FULL                                                      \
	"void main() {\n"                                         \
	"	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n" \
	"	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"   \
	"}\n"
#define FS_GREEN "out vec4 o; void main() { o = vec4(0, 1, 0, 1); }\n"
#define FS_COLOR "uniform vec4 c; out vec4 o; void main() { o = c; }\n"

static void set_color(GLuint p, float r, float g, float b, float a)
{
	glUniform4f(glGetUniformLocation(p, "c"), r, g, b, a);
}

static void test_clear(void)
{
	target(GL_RGBA8, 0, NULL);
	glClearColor(0, 1, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	full_target("clear", GREEN);
}

static void test_triangle(void)
{
	target(GL_RGBA8, 0, NULL);
	draw_program(FULL, NULL, FS_GREEN, NULL);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	full_target("triangle", GREEN);
}

static void test_texture(void)
{
	unsigned texels[16];
	GLuint t;
	int n;

	for (int i = 0; i < 16; i++)
		texels[i] = (i ^ (i >> 2)) & 1 ? GREEN : RED;
	target(GL_RGBA8, 0, NULL);
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_2D, t);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA,
		     GL_UNSIGNED_BYTE, texels);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	draw_program(FULL, NULL,
		     "uniform sampler2D s; out vec4 o;\n"
		     "void main() { o = texture(s, gl_FragCoord.xy / 256.0); }\n",
		     NULL);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	n = count(GREEN);
	result("texture", n == W * W / 2 && count(RED) == W * W / 2, n);
}

static void test_instances(void)
{
	static const float color[4] = { 0, 1, 0, 1 };
	GLuint p, b;

	target(GL_RGBA8, 0, NULL);
	p = draw_program("void main() {\n"
			 "	vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) +\n"
			 "		 vec2(gl_InstanceID & 3, gl_InstanceID >> 2);\n"
			 "	gl_Position = vec4(q * 0.5 - 1.0, 0.0, 1.0);\n"
			 "}\n", NULL,
			 "layout(std140) uniform B { vec4 c; };\n"
			 "out vec4 o; void main() { o = c; }\n", NULL);
	glGenBuffers(1, &b);
	glBindBuffer(GL_UNIFORM_BUFFER, b);
	glBufferData(GL_UNIFORM_BUFFER, sizeof(color), color, GL_STATIC_DRAW);
	glUniformBlockBinding(p, 0, 0);
	glBindBufferBase(GL_UNIFORM_BUFFER, 0, b);
	glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, 16);
	full_target("uniform-instances", GREEN);
}

static void test_depth(void)
{
	GLuint p, depth;

	target(GL_RGBA8, 0, NULL);
	glGenRenderbuffers(1, &depth);
	glBindRenderbuffer(GL_RENDERBUFFER, depth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, W);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
				  GL_RENDERBUFFER, depth);
	glEnable(GL_DEPTH_TEST);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	p = draw_program("uniform float z;\n"
			 "void main() {\n"
			 "	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
			 "	gl_Position = vec4(p * 2.0 - 1.0, z, 1.0);\n"
			 "}\n", NULL, FS_COLOR, NULL);
	/* The second one is behind. */
	for (int i = 0; i < 2; i++) {
		glUniform1f(glGetUniformLocation(p, "z"), i - 0.5f);
		set_color(p, i, !i, 0, 1);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
	glDisable(GL_DEPTH_TEST);
	full_target("depth", GREEN);
}

static void test_resolve(void)
{
	const GLuint from = target(GL_RGBA8, 4, NULL);
	GLuint to;
	int mixed;

	/* Half of the target: the pixels of the diagonal are mixed. */
	draw_program("void main() {\n"
		     "	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
		     "	gl_Position = vec4(p - 1.0, 0.0, 1.0);\n"
		     "}\n", NULL, FS_GREEN, NULL);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	to = target(GL_RGBA8, 0, NULL);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, from);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, to);
	glBlitFramebuffer(0, 0, W, W, 0, 0, W, W, GL_COLOR_BUFFER_BIT,
			  GL_NEAREST);
	glBindFramebuffer(GL_FRAMEBUFFER, to);
	mixed = W * W - count(GREEN) - count(BLACK);
	result("resolve", mixed >= W - 1 && mixed <= 2 * W, mixed);
}

/* Zink sets all of this with dynamic states. */
static void test_blend(void)
{
	static const struct {
		const char *name;
		int enable;
		GLenum src, dst, equation;
		unsigned expected;
	} cases[] = {
		{ "blend-off", 0, GL_ONE, GL_ONE, GL_FUNC_ADD, 0x00003300 },
		{ "blend-add", 1, GL_ONE, GL_ONE, GL_FUNC_ADD, 0xff006600 },
		{ "blend-alpha", 1, GL_SRC_ALPHA, GL_ONE, GL_FUNC_ADD, BLACK },
		{ "blend-replace", 1, GL_ONE, GL_ZERO, GL_FUNC_ADD, 0x00003300 },
		{ "blend-max", 1, GL_ONE, GL_ONE, GL_MAX, 0xff003300 },
	};
	const GLuint p = draw_program(FULL, NULL, FS_COLOR, NULL);

	set_color(p, 0, 0.2f, 0, 0);
	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		target(GL_RGBA8, 0, NULL);
		if (cases[i].enable)
			glEnable(GL_BLEND);
		glBlendFunc(cases[i].src, cases[i].dst);
		glBlendEquation(cases[i].equation);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glDisable(GL_BLEND);
		full_target(cases[i].name, cases[i].expected);
	}
	glBlendEquation(GL_FUNC_ADD);

	target(GL_RGBA8, 0, NULL);
	set_color(p, 1, 1, 1, 1);
	glColorMask(GL_FALSE, GL_TRUE, GL_FALSE, GL_FALSE);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	full_target("color-mask", GREEN);
}

static void capture(const char *name, int discard)
{
	enum { N = 1024 };
	GLuint b, q, written = 0;
	const int *data;
	int n = 0;

	target(GL_RGBA8, 0, NULL);
	glGenBuffers(1, &b);
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, b);
	glBufferData(GL_TRANSFORM_FEEDBACK_BUFFER, N * 4, NULL,
		     GL_DYNAMIC_READ);
	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, b);
	draw_program("flat out int v;\n"
		     "void main() {\n"
		     "	v = gl_VertexID * 3 + 1;\n"
		     "	gl_Position = vec4(0, 0, 0, 1);\n"
		     "	gl_PointSize = 1.0;\n"
		     "}\n", NULL, FS_GREEN, "v");
	if (discard)
		glEnable(GL_RASTERIZER_DISCARD);
	glGenQueries(1, &q);
	glBeginQuery(GL_TRANSFORM_FEEDBACK_PRIMITIVES_WRITTEN, q);
	glBeginTransformFeedback(GL_POINTS);
	glDrawArrays(GL_POINTS, 0, N);
	glEndTransformFeedback();
	glEndQuery(GL_TRANSFORM_FEEDBACK_PRIMITIVES_WRITTEN);
	glDisable(GL_RASTERIZER_DISCARD);
	glGetQueryObjectuiv(q, GL_QUERY_RESULT, &written);
	data = glMapBufferRange(GL_TRANSFORM_FEEDBACK_BUFFER, 0, N * 4,
				GL_MAP_READ_BIT);
	for (int i = 0; data && i < N; i++)
		n += data[i] == i * 3 + 1;
	glUnmapBuffer(GL_TRANSFORM_FEEDBACK_BUFFER);
	result(name, n == N && written == N, n);
}

static void test_query(void)
{
	const GLenum type = es ? GL_ANY_SAMPLES_PASSED : GL_SAMPLES_PASSED;
	GLuint q, n = 0;

	target(GL_RGBA8, 0, NULL);
	draw_program(FULL, NULL, FS_GREEN, NULL);
	glGenQueries(1, &q);
	glBeginQuery(type, q);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glEndQuery(type);
	glGetQueryObjectuiv(q, GL_QUERY_RESULT, &n);
	result("occlusion-query", n == (es ? 1 : W * W), n);
}

static void test_compute(void)
{
	enum { N = 4096 };
	const unsigned *data;
	GLuint b, t;
	int n = 0;

	if (!es && !has("GL_ARB_compute_shader")) {
		skip("compute", "no ARB_compute_shader");
		return;
	}

	glGenBuffers(1, &b);
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, b);
	glBufferData(GL_SHADER_STORAGE_BUFFER, N * 4, NULL, GL_DYNAMIC_READ);
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, b);
	compute_program("layout(local_size_x = 64) in;\n"
			"layout(std430, binding = 0) buffer B { uint v[]; };\n"
			"void main() {\n"
			"	uint i = gl_GlobalInvocationID.x;\n"
			"	v[i] = i * 7u;\n"
			"}\n");
	glDispatchCompute(N / 64, 1, 1);
	glMemoryBarrier(GL_ALL_BARRIER_BITS);
	data = glMapBufferRange(GL_SHADER_STORAGE_BUFFER, 0, N * 4,
				GL_MAP_READ_BIT);
	for (unsigned i = 0; data && i < N; i++)
		n += data[i] == i * 7;
	glUnmapBuffer(GL_SHADER_STORAGE_BUFFER);
	result("compute-buffer", n == N, n);

	target(GL_RGBA8, 0, &t);
	compute_program("layout(local_size_x = 8, local_size_y = 8) in;\n"
			"layout(rgba8, binding = 0) writeonly uniform image2D i;\n"
			"void main() {\n"
			"	imageStore(i, ivec2(gl_GlobalInvocationID.xy),\n"
			"		   vec4(0, 1, 0, 1));\n"
			"}\n");
	glBindImageTexture(0, t, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
	glDispatchCompute(W / 8, W / 8, 1);
	glMemoryBarrier(GL_ALL_BARRIER_BITS);
	full_target("compute-image", GREEN);
}

/* OpenGL 3.2 has them, but Mesa reports 3.3 without them. */
static void test_geometry(void)
{
	GLint vertices = 0;

	if (es)
		return;
	glGetIntegerv(GL_MAX_GEOMETRY_OUTPUT_VERTICES, &vertices);
	if (vertices < 4) {
		skip("geometry-shader", "not supported");
		return;
	}
	target(GL_RGBA8, 0, NULL);
	draw_program("void main() { gl_Position = vec4(0, 0, 0, 1); }\n",
		     "layout(points) in;\n"
		     "layout(triangle_strip, max_vertices = 4) out;\n"
		     "void main() {\n"
		     "	for (int i = 0; i < 4; i++) {\n"
		     "		gl_Position = vec4(vec2(i & 1, i >> 1) * 2.0 - 1.0,\n"
		     "				   0.0, 1.0);\n"
		     "		EmitVertex();\n"
		     "	}\n"
		     "	EndPrimitive();\n"
		     "}\n", FS_GREEN, NULL);
	glDrawArrays(GL_POINTS, 0, 1);
	full_target("geometry-shader", GREEN);
}

/* ---- caps ---- */

static void missing(const char *version, const char *list)
{
	char text[1024];
	int n = 0;

	snprintf(text, sizeof(text), "%s", list);
	printf("%s lacks:", version);
	for (char *e = strtok(text, " "); e; e = strtok(NULL, " ")) {
		char name[80];

		snprintf(name, sizeof(name), "GL_%s", e);
		if (!has(name)) {
			printf(" %s", e);
			n++;
		}
	}
	printf("%s\n", n ? "" : " no extension");
}

static void caps(void)
{
#define LIMIT(name)                                       \
	do {                                              \
		GLint v = -1;                             \
		glGetIntegerv(GL_##name, &v);             \
		printf("%-28s %d\n", #name, v);           \
	} while (0)
	LIMIT(MAX_TEXTURE_SIZE);
	LIMIT(MAX_RENDERBUFFER_SIZE);
	LIMIT(MAX_SAMPLES);
	LIMIT(MAX_COLOR_ATTACHMENTS);
	LIMIT(MAX_GEOMETRY_OUTPUT_VERTICES);
	missing("4.0", "ARB_draw_buffers_blend ARB_draw_indirect ARB_gpu_shader5 ARB_gpu_shader_fp64 ARB_sample_shading ARB_tessellation_shader ARB_texture_buffer_object_rgb32 ARB_texture_cube_map_array ARB_texture_query_lod ARB_transform_feedback2 ARB_transform_feedback3");
	missing("4.1", "ARB_ES2_compatibility ARB_shader_precision ARB_vertex_attrib_64bit ARB_viewport_array");
	missing("4.2", "ARB_base_instance ARB_conservative_depth ARB_internalformat_query ARB_shader_atomic_counters ARB_shader_image_load_store ARB_shading_language_420pack ARB_shading_language_packing ARB_texture_compression_bptc ARB_transform_feedback_instanced");
	missing("4.3", "ARB_ES3_compatibility ARB_arrays_of_arrays ARB_compute_shader ARB_copy_image ARB_explicit_uniform_location ARB_fragment_layer_viewport ARB_framebuffer_no_attachments ARB_internalformat_query2 ARB_robust_buffer_access_behavior ARB_shader_image_size ARB_shader_storage_buffer_object ARB_stencil_texturing ARB_texture_buffer_range ARB_texture_query_levels ARB_texture_view");
	missing("4.4", "ARB_buffer_storage ARB_enhanced_layouts ARB_query_buffer_object ARB_texture_mirror_clamp_to_edge ARB_texture_stencil8 ARB_vertex_type_10f_11f_11f_rev");
	missing("4.5", "ARB_ES3_1_compatibility ARB_clip_control ARB_conditional_render_inverted ARB_cull_distance ARB_derivative_control ARB_shader_texture_image_samples NV_texture_barrier");
	missing("4.6", "ARB_gl_spirv ARB_spirv_extensions ARB_indirect_parameters ARB_polygon_offset_clamp ARB_shader_atomic_counter_ops ARB_shader_draw_parameters ARB_shader_group_vote ARB_texture_filter_anisotropic ARB_transform_feedback_overflow_query");
}

int main(int argc, char **argv)
{
	const EGLint attribs[] = {
		EGL_CONTEXT_MAJOR_VERSION, 3,
		EGL_CONTEXT_MINOR_VERSION, 1,
		EGL_NONE,
	};
	PFNEGLGETPLATFORMDISPLAYEXTPROC get_display;
	EGLContext context;
	EGLDisplay display;
	GLuint vao;

	es = argc > 1 && !strcmp(argv[1], "es");

	get_display = (void *)eglGetProcAddress("eglGetPlatformDisplayEXT");
	if (!get_display)
		return 2;
	display = get_display(EGL_PLATFORM_SURFACELESS_MESA,
			      EGL_DEFAULT_DISPLAY, NULL);
	if (!eglInitialize(display, NULL, NULL) ||
	    !eglBindAPI(es ? EGL_OPENGL_ES_API : EGL_OPENGL_API)) {
		printf("no EGL\n");
		return 2;
	}
	context = eglCreateContext(display, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT,
				   attribs);
	if (!context || !eglMakeCurrent(display, EGL_NO_SURFACE,
					EGL_NO_SURFACE, context)) {
		printf("no context\n");
		return 2;
	}
	printf("%s\nGLSL %s\n%s\n", glGetString(GL_VERSION),
	       glGetString(GL_SHADING_LANGUAGE_VERSION),
	       glGetString(GL_RENDERER));

	if (argc > 1 && !strcmp(argv[1], "caps")) {
		caps();
		return 0;
	}

	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	test_clear();
	test_triangle();
	test_texture();
	test_instances();
	test_depth();
	test_resolve();
	test_blend();
	capture("capture", 0);
	capture("capture-discard", 1);
	test_query();
	test_compute();
	test_geometry();
	printf("END pass=%d fails=%d\n", passed, failed);
	return failed != 0;
}
