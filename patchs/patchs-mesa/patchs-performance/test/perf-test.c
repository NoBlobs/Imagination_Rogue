// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// Tests the optional features that make applications faster, and checks the results. See
// ../README.md.
// Usage: perf-test [name]...   (no name: all of the tests)
// Environment: VKLIB = driver to load without the loader; NOGPU=1 = the device doesn't run the
// shaders (drm-shim): the results that it would have written aren't checked; VERBOSE=1 = each failure
// of msrtss and link; SPLIT=1..5 = the pipelines of all of the tests are linked from libraries;
// LINKS=n = how many pipelines link makes, SEED=n = other ones; MSFORMAT=0..3 = msrtss with only one of the formats, to run them at the same time.
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include "sh.h"

#define FN(X)                                                                                              \
  X(vkEnumeratePhysicalDevices)                                                                            \
  X(vkGetPhysicalDeviceFeatures2) X(vkGetPhysicalDeviceProperties2) X(vkGetPhysicalDeviceMemoryProperties) \
      X(vkEnumerateDeviceExtensionProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr)                     \
          X(vkGetPhysicalDeviceImageFormatProperties) X(vkGetPhysicalDeviceFormatProperties2)
#define FD(X)                                                                                            \
  X(vkGetDeviceQueue)                                                                                    \
  X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory)              \
      X(vkFreeMemory) X(vkBindBufferMemory) X(vkMapMemory) X(vkFlushMappedMemoryRanges)                  \
          X(vkInvalidateMappedMemoryRanges) X(vkCreateImage) X(vkGetImageMemoryRequirements)             \
              X(vkBindImageMemory) X(vkCreateImageView) X(vkCreateDescriptorSetLayout)                   \
                  X(vkCreatePipelineLayout) X(vkCreateDescriptorPool) X(vkAllocateDescriptorSets)        \
                      X(vkUpdateDescriptorSets) X(vkCreateShaderModule) X(vkCreateComputePipelines)      \
                          X(vkCreateGraphicsPipelines) X(vkDestroyPipeline) X(vkCreatePipelineCache)     \
                              X(vkGetPipelineCacheData) X(vkDestroyPipelineCache) X(vkCreateCommandPool) \
  X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCmdPipelineBarrier)      \
      X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) X(vkCmdPushConstants) X(vkCmdDispatch)             \
          X(vkCmdCopyImageToBuffer) X(vkCmdBeginRendering) X(vkCmdEndRendering) X(vkCmdDraw)             \
              X(vkCmdDrawIndexed) X(vkCmdBindVertexBuffers) X(vkCmdBindIndexBuffer) X(vkCmdCopyBuffer)   \
                  X(vkCreateFence) X(vkResetFences) X(vkWaitForFences) X(vkQueueSubmit)       \
                      X(vkCmdDrawMultiEXT) X(vkCmdDrawMultiIndexedEXT) X(vkCmdSetCullMode)                  \
  X(vkCmdSetFrontFace) X(vkCmdSetDepthBiasEnable) X(vkCmdSetPrimitiveTopology) X(vkCmdSetLogicOpEXT)      \
      X(vkCmdSetLogicOpEnableEXT) X(vkCmdSetColorBlendEnableEXT) X(vkCmdSetColorBlendEquationEXT)         \
          X(vkCmdSetColorWriteMaskEXT) X(vkCmdSetPolygonModeEXT) X(vkCmdSetLineRasterizationModeEXT)      \
              X(vkCmdSetLineStippleEnableEXT) X(vkCmdSetDepthClampEnableEXT) X(vkCmdSetDepthClipEnableEXT) \
                  X(vkCmdSetProvokingVertexModeEXT) X(vkCmdSetDepthClipNegativeOneToOneEXT)               \
                      X(vkCmdSetVertexInputEXT) X(vkCmdClearAttachments)                 \
  X(vkCreateRenderPass) X(vkCreateFramebuffer) X(vkCmdBeginRenderPass) X(vkCmdEndRenderPass) X(vkCmdNextSubpass)                  \
  X(vkCreateRenderPass2) X(vkDestroyRenderPass) X(vkDestroyFramebuffer) X(vkDestroyImage) X(vkDestroyImageView) \
  X(vkCmdSetStencilTestEnable) X(vkCmdSetDepthCompareOp) X(vkCmdSetDepthWriteEnable)
#define X(n) static PFN_##n n;
FN(X)
FD(X)
#undef X
#define CK(x)                                            \
  do {                                                   \
    VkResult r_ = (x);                                   \
    if (r_) {                                            \
      printf("ERR line %d %s = %d\n", __LINE__, #x, r_); \
      exit(2);                                           \
    }                                                    \
  } while (0)

static VkPhysicalDevice pd;
static VkDevice dev;
static VkQueue q;
static VkPhysicalDeviceMemoryProperties mp;
static VkCommandBuffer cb;
static VkFence fe;
static int fails, nogpu;
static char device[256];
static VkExtensionProperties ep[512];
static uint32_t nep;

static int has(const char* n) {
  for (uint32_t i = 0; i < nep; i++)
    if (!strcmp(ep[i].extensionName, n)) return 1;
  return 0;
}
static void res(const char* n, int bad, const char* d) {
  printf("%s %-14s %s\n", bad ? "FAIL" : "PASS", n, d);
  fflush(stdout);
  fails += !!bad;
}
static void skip(const char* n, const char* d) { printf("SKIP %-14s %s\n", n, d); }
static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec * 1e-6;
}

// ---- memory
typedef struct {
  VkBuffer b;
  VkDeviceMemory m;
  void* p;
  VkDeviceSize sz;
} Buf;
static int mtype(uint32_t bits, uint32_t f) {
  for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
    if ((bits >> i & 1) && (mp.memoryTypes[i].propertyFlags & f) == f) return i;
  return -1;
}
static Buf buf_t(VkDeviceSize sz, int type) {
  Buf r = {.sz = sz};
  CK(vkCreateBuffer(dev,
                    &(VkBufferCreateInfo){VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = sz,
                                          .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                                                   VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                                                   VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                                   VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
                                                   VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
                                                   VK_BUFFER_USAGE_INDEX_BUFFER_BIT},
                    0, &r.b));
  VkMemoryRequirements mr;
  vkGetBufferMemoryRequirements(dev, r.b, &mr);
  if (type < 0)
    type = mtype(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
  CK(vkAllocateMemory(dev, &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size, type}, 0,
                      &r.m));
  CK(vkBindBufferMemory(dev, r.b, r.m, 0));
  CK(vkMapMemory(dev, r.m, 0, VK_WHOLE_SIZE, 0, &r.p));
  return r;
}
static Buf buf(VkDeviceSize sz) { return buf_t(sz, -1); }
static void buf_free(Buf* b) {
  vkDestroyBuffer(dev, b->b, 0);
  vkFreeMemory(dev, b->m, 0);
}

// ---- commands
static void begin(void) {
  CK(vkBeginCommandBuffer(cb, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}));
}
static void barrier(void) {
  VkMemoryBarrier b = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, VK_ACCESS_MEMORY_WRITE_BIT,
                       VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                       VK_PIPELINE_STAGE_ALL_COMMANDS_BIT | VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &b, 0, 0, 0, 0);
}
static void end(void) {
  barrier();
  CK(vkEndCommandBuffer(cb));
  CK(vkQueueSubmit(
      q, 1, &(VkSubmitInfo){VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb}, fe));
  CK(vkWaitForFences(dev, 1, &fe, 1, 20000000000ull));
  CK(vkResetFences(dev, 1, &fe));
}

// ---- shaders
static VkShaderModule mod(const uint32_t* c, size_t s) {
  VkShaderModule m;
  CK(vkCreateShaderModule(
      dev, &(VkShaderModuleCreateInfo){VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = s, .pCode = c}, 0,
      &m));
  return m;
}
#define STG(b, c)                                                                             \
  (VkPipelineShaderStageCreateInfo) {                                                         \
    VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_##b##_BIT, \
    .module = mod(c, sizeof c), .pName = "main"                                               \
  }

// ---- render target of 64x64
#define SZ 64
typedef struct {
  VkImage i;
  VkImageView v;
} Img;
static Img image(VkFormat f, int samples, VkImageUsageFlags us, VkImageCreateFlags fl) {
  Img r;
  CK(vkCreateImage(dev,
                   &(VkImageCreateInfo){VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .flags = fl,
                                        .imageType = VK_IMAGE_TYPE_2D, .format = f, .extent = {SZ, SZ, 1},
                                        .mipLevels = 1, .arrayLayers = 1, .samples = samples, .usage = us},
                   0, &r.i));
  VkMemoryRequirements mr;
  vkGetImageMemoryRequirements(dev, r.i, &mr);
  VkDeviceMemory m;
  CK(vkAllocateMemory(dev,
                      &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size,
                                              mtype(mr.memoryTypeBits, 0)},
                      0, &m));
  CK(vkBindImageMemory(dev, r.i, m, 0));
  CK(vkCreateImageView(dev,
                       &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = r.i,
                                                .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = f,
                                                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}},
                       0, &r.v));
  return r;
}
static void general(VkImage i) {
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, 0, 0, 0,
                       1,
                       &(VkImageMemoryBarrier){VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0,
                                               VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
                                               VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, -1u, -1u, i,
                                               {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}});
}
static Img rt;    // R8G8B8A8_UNORM
static Buf back;  // its pixels
static VkPipelineLayout pl0;
static void rbegin(const void* next, VkImageView v, VkRenderingFlags fl) {
  VkRenderingAttachmentInfo ca = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = v,
                                  .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                  .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
  vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, next, fl, {{0, 0}, {SZ, SZ}}, 1,
                                             0, 1, &ca});
}
static void readback(VkImage i) {
  barrier();
  vkCmdCopyImageToBuffer(cb, i, VK_IMAGE_LAYOUT_GENERAL, back.b, 1,
                         &(VkBufferImageCopy){.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                              .imageExtent = {SZ, SZ, 1}});
}
static uint32_t px(int x, int y) { return ((uint32_t*)back.p)[y * SZ + x]; }

// A graphics pipeline and all of its state, to change parts of it before creating it.
typedef struct {
  VkPipelineShaderStageCreateInfo ss[2];
  VkVertexInputBindingDescription vb[8];
  VkVertexInputAttributeDescription va[16];
  VkPipelineVertexInputStateCreateInfo vi;
  VkPipelineInputAssemblyStateCreateInfo ia;
  VkViewport vp;
  VkRect2D sc;
  VkPipelineViewportStateCreateInfo vs;
  VkPipelineRasterizationStateCreateInfo rs;
  VkPipelineMultisampleStateCreateInfo ms;
  VkPipelineColorBlendAttachmentState ba[8];
  VkPipelineColorBlendStateCreateInfo cs;
  VkDynamicState dy[40];
  VkPipelineDynamicStateCreateInfo ds;
  VkFormat f[8];
  VkPipelineRenderingCreateInfo ri;
  VkGraphicsPipelineCreateInfo gp;
} Pso;
typedef struct {
  float pos[2];
  uint8_t col[4];
  float off[2];
  float z;
} Vtx;
static Pso* pso(const uint32_t* v, size_t vs, const uint32_t* f, size_t fs) {
  Pso* p = calloc(1, sizeof *p);
  p->ss[0] = (VkPipelineShaderStageCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                                               .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = mod(v, vs),
                                               .pName = "main"};
  p->ss[1] = (VkPipelineShaderStageCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                                               .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = mod(f, fs),
                                               .pName = "main"};
  p->vb[0] = (VkVertexInputBindingDescription){0, sizeof(Vtx), VK_VERTEX_INPUT_RATE_VERTEX};
  p->va[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vtx, pos)};
  p->va[1] = (VkVertexInputAttributeDescription){1, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(Vtx, col)};
  p->va[2] = (VkVertexInputAttributeDescription){2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vtx, off)};
  p->va[3] = (VkVertexInputAttributeDescription){3, 0, VK_FORMAT_R32_SFLOAT, offsetof(Vtx, z)};
  p->vi = (VkPipelineVertexInputStateCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, 0, 0, 1,
                                                 p->vb, 4, p->va};
  p->ia = (VkPipelineInputAssemblyStateCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                                   .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
  p->vp = (VkViewport){0, 0, SZ, SZ, 0, 1};
  p->sc = (VkRect2D){{0, 0}, {SZ, SZ}};
  p->vs = (VkPipelineViewportStateCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, 0, 0, 1, &p->vp,
                                              1, &p->sc};
  p->rs = (VkPipelineRasterizationStateCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                                   .lineWidth = 1};
  p->ms = (VkPipelineMultisampleStateCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                                 .rasterizationSamples = 1};
  for (int i = 0; i < 8; i++) {
    p->ba[i].colorWriteMask = 15;
    p->f[i] = VK_FORMAT_R8G8B8A8_UNORM;
  }
  p->cs = (VkPipelineColorBlendStateCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                                .attachmentCount = 1, .pAttachments = p->ba};
  p->ds = (VkPipelineDynamicStateCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                                             .pDynamicStates = p->dy};
  p->ri = (VkPipelineRenderingCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
                                          .colorAttachmentCount = 1, .pColorAttachmentFormats = p->f};
  p->gp = (VkGraphicsPipelineCreateInfo){VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                                         &p->ri,
                                         .stageCount = 2,
                                         .pStages = p->ss,
                                         .pVertexInputState = &p->vi,
                                         .pInputAssemblyState = &p->ia,
                                         .pViewportState = &p->vs,
                                         .pRasterizationState = &p->rs,
                                         .pMultisampleState = &p->ms,
                                         .pColorBlendState = &p->cs,
                                         .pDynamicState = &p->ds,
                                         .layout = pl0};
  return p;
}
// The same pipeline, linked from libraries. Everything that a part ignores is wrong on purpose.
static int split;           // how to split it, 0 doesn't
static int split_all;       // the same, for the tests that don't choose
static VkPipelineLayout part_layout[2];  // the ones of the shaders, if they aren't the one of the pipeline
enum { L_VI = 1, L_PR = 2, L_FS = 4, L_FO = 8 };
static VkPipeline library_(const Pso* p, int parts, int n, const VkPipeline* libs, int link) {
  VkGraphicsPipelineLibraryCreateInfoEXT gi = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_LIBRARY_CREATE_INFO_EXT,
                                               (void*)p->gp.pNext, parts};
  VkPipelineLibraryCreateInfoKHR li = {VK_STRUCTURE_TYPE_PIPELINE_LIBRARY_CREATE_INFO_KHR, &gi, n, libs};
  VkPipelineRenderingCreateInfo ri = p->ri;
  VkGraphicsPipelineCreateInfo gp = p->gp;
  gp.pNext = &li;
  if (!parts) li.pNext = p->gp.pNext;  // only links
  if (!link) gp.flags |= VK_PIPELINE_CREATE_LIBRARY_BIT_KHR;
  if (!(parts & L_FO) && p->gp.pNext == &p->ri) {  // only the view mask counts
    ri.colorAttachmentCount = 0;
    ri.pColorAttachmentFormats = 0;
    ri.depthAttachmentFormat = ri.stencilAttachmentFormat = 0;
    gi.pNext = &ri;
  }
  if (!(parts & L_VI)) gp.pVertexInputState = 0, gp.pInputAssemblyState = 0;
  if (!(parts & L_PR)) gp.pRasterizationState = 0, gp.pViewportState = 0;
  if (!(parts & L_FS)) gp.pDepthStencilState = 0;
  if (!(parts & L_FO)) gp.pColorBlendState = 0;
  if (!(parts & (L_FS | L_FO))) gp.pMultisampleState = 0;
  gp.stageCount = !!(parts & L_PR) + (parts & L_FS && p->gp.stageCount > 1);
  if (!(parts & L_PR)) gp.pStages++;
  if (!(parts & (L_PR | L_FS)) && !link) gp.layout = 0;
  if (part_layout[0] && !link && (parts & (L_PR | L_FS)) == L_PR) gp.layout = part_layout[0];
  if (part_layout[0] && !link && (parts & (L_PR | L_FS)) == L_FS) gp.layout = part_layout[1];
  VkPipeline r;
  CK(vkCreateGraphicsPipelines(dev, 0, 1, &gp, 0, &r));
  return r;
}
static VkPipeline* libs_;
static int nlibs, maxlibs;
static void free_libs(void) {
  while (nlibs) vkDestroyPipeline(dev, libs_[--nlibs], 0);
}
static VkPipeline split_pipe(const Pso* p) {
  static const uint8_t how[][4] = {{L_VI, L_PR, L_FS, L_FO}, {L_FO | L_FS, L_VI | L_PR}, {L_PR | L_FS | L_FO, L_VI},
                                   {L_VI | L_FO, L_PR | L_FS}};
  VkPipeline l[6], r;
  int n = 0;
  if (split <= 4) {
    for (; n < 4 && how[split - 1][n]; n++) l[n] = library_(p, how[split - 1][n], 0, 0, 0);
    r = library_(p, 0, n, l, 1);
  } else {  // a library made of libraries, and the last part in the call that links
    l[n++] = library_(p, L_VI, 0, 0, 0);
    l[n++] = library_(p, L_FS, 0, 0, 0);
    l[n++] = library_(p, L_PR, 2, l, 0);
    r = library_(p, L_FO, 1, &l[2], 1);
  }
  if (nlibs + 6 > maxlibs) libs_ = realloc(libs_, (maxlibs += 1024) * sizeof *libs_);
  while (n--) libs_[nlibs++] = l[n];  // they have to live as long as the pipeline
  return r;
}
static VkPipeline pipe_(Pso* p) {
  VkPipeline r;
  if (split) return split_pipe(p);
  if (split_all) {
    split = split_all;
    r = split_pipe(p);
    split = 0;
    return r;
  }
  CK(vkCreateGraphicsPipelines(dev, 0, 1, &p->gp, 0, &r));
  return r;
}
// a rectangle of pixels
static void quad(Vtx* v, int x0, int y0, int x1, int y1, uint32_t col) {
  static const uint8_t c[6][2] = {{0, 0}, {1, 0}, {0, 1}, {0, 1}, {1, 0}, {1, 1}};
  for (int i = 0; i < 6; i++) {
    float x = (c[i][0] ? x1 : x0) * 2.f / SZ - 1, y = (c[i][1] ? y1 : y0) * 2.f / SZ - 1;
    v[i] = (Vtx){{x - 0.25f, y + 0.5f}, {col, col >> 8, col >> 16, col >> 24}, {0.25f, -0.5f}, 0.5f};
  }
}

// ---- pipeline cache
static VkDescriptorSetLayout sl0;
static VkPipelineCache pcache(const void* d, size_t n) {
  VkPipelineCache c;
  CK(vkCreatePipelineCache(dev, &(VkPipelineCacheCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO, 0, 0, n, d},
                           0, &c));
  return c;
}
static VkResult mk(int kind, VkPipelineCache c, uint32_t fl, float scale, VkPipeline* p, int* hit) {
  VkPipelineCreationFeedback fb = {0};
  VkPipelineCreationFeedbackCreateInfo fi = {VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO, 0, &fb};
  VkResult r;
  *p = 0;
  if (kind == 0) {
    static VkShaderModule m;
    if (!m) m = mod(fill_comp, sizeof fill_comp);
    r = vkCreateComputePipelines(
        dev, c, 1,
        &(VkComputePipelineCreateInfo){VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, &fi, fl,
                                       {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0,
                                        VK_SHADER_STAGE_COMPUTE_BIT, m, "main"},
                                       pl0},
        0, p);
  } else {
    Pso* s = pso(color_vert, sizeof color_vert, color_frag, sizeof color_frag);
    VkSpecializationMapEntry me = {0, 0, 4};
    VkSpecializationInfo si = {1, &me, 4, &scale};
    s->ss[1].pSpecializationInfo = &si;
    if (kind == 2) s->ba[0] = (VkPipelineColorBlendAttachmentState){1, 1, 1, 0, 1, 1, 0, 15};
    s->ri.pNext = &fi;
    s->gp.flags = fl;
    r = vkCreateGraphicsPipelines(dev, c, 1, &s->gp, 0, p);
    free(s);
  }
  *hit = fb.flags >> 1 & 1;
  return r;
}
// draws or computes with a pipeline, and returns a hash of the result
static uint32_t use(int kind, VkPipeline p, VkDescriptorSet ds, Buf* b, Buf* vb) {
  begin();
  if (kind == 0) {
    uint32_t k[2] = {7, 11};
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, p);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl0, 0, 1, &ds, 0, 0);
    vkCmdPushConstants(cb, pl0, VK_SHADER_STAGE_ALL, 0, 8, k);
    vkCmdDispatch(cb, 4, 1, 1);
  } else {
    general(rt.i);
    rbegin(0, rt.v, 0);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
    vkCmdBindVertexBuffers(cb, 0, 1, &vb->b, &(VkDeviceSize){0});
    vkCmdDraw(cb, 12, 1, 0, 0);
    vkCmdEndRendering(cb);
    readback(rt.i);
  }
  end();
  const uint32_t* w = kind ? back.p : b->p;
  uint32_t h = 0;
  for (int i = 0; i < (kind ? SZ * SZ : 256); i++) h = (h ^ w[i]) * 16777619u;
  return h;
}
static void t_pcache(void) {
  Buf b = buf(1024), vb = buf(12 * sizeof(Vtx));
  quad(vb.p, 4, 4, 40, 40, 0xff204060);
  quad((Vtx*)vb.p + 6, 20, 20, 60, 60, 0xff406020);
  VkDescriptorPool dp;
  CK(vkCreateDescriptorPool(dev,
                            &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1,
                                                          .poolSizeCount = 1,
                                                          .pPoolSizes = &(VkDescriptorPoolSize){7, 1}},
                            0, &dp));
  VkDescriptorSet ds;
  CK(vkAllocateDescriptorSets(
      dev, &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, dp, 1, &sl0}, &ds));
  vkUpdateDescriptorSets(dev, 1,
                         &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, ds, 0, 0, 1, 7, 0,
                                                 &(VkDescriptorBufferInfo){b.b, 0, VK_WHOLE_SIZE}},
                         0, 0);
  static const char* kn[] = {"compute", "graphics", "blending"};
  // a different constant in each run, so that the first creation isn't in the disk cache
  float salt = 1 + (time(0) & 0xffff) * 1e-9f;
  for (int k = 0; k < 3; k++) {
    char d[200];
    int hit, h[5];
    VkPipeline p[6];
    VkPipelineCache c = pcache(0, 0);
    const uint32_t need = VK_PIPELINE_CREATE_FAIL_ON_PIPELINE_COMPILE_REQUIRED_BIT;
    VkResult r0 = mk(k, c, need, salt, &p[0], &h[0]);
    double t0 = now();
    CK(mk(k, c, 0, salt, &p[1], &h[1]));
    double t1 = now();
    CK(mk(k, c, 0, salt, &p[2], &h[2]));
    double t2 = now();
    VkResult r3 = mk(k, c, need, salt, &p[3], &h[3]);
    // through the data that the application saves
    size_t n = 0;
    CK(vkGetPipelineCacheData(dev, c, &n, 0));
    uint8_t* data = malloc(n);
    CK(vkGetPipelineCacheData(dev, c, &n, data));
    VkPipelineCache c2 = pcache(data, n);
    CK(mk(k, c2, 0, salt, &p[4], &h[4]));
    if (!h[2] && n <= 32) {  // only the header
      skip("pcache", "the driver keeps nothing in the cache");
      return;
    }
    uint32_t w[5] = {0};
    for (int i = 1; i < 5; i++)
      if (p[i]) w[i] = use(k, p[i], ds, &b, &vb);
    int same = w[1] == w[2] && w[2] == w[3] && w[3] == w[4];
    // other state isn't the same pipeline
    int other = 0;
    if (k) {
      CK(mk(k, c, 0, salt * 0.5f, &p[5], &other));
      if (!nogpu) same &= use(k, p[5], ds, &b, &vb) != w[1];
    }
    // the first can only be in the disk cache if there is one
    int bad = !same || other || !h[2] || !h[3] || !h[4] || r3 || (k && r0 != VK_PIPELINE_COMPILE_REQUIRED);
    snprintf(d, sizeof d, "%s: hits %d%d%d%d, %.2f ms, then %.2f ms, %zu bytes, only if cached: %d then %d", kn[k],
             h[1], h[2], h[3], h[4], t1 - t0, t2 - t1, n, r0, r3);
    res("pcache", bad, d);
    // wrong data has to be ignored
    int done = 0;
    srand(k);
    for (int i = 0; i < 200; i++) {
      uint8_t* x = malloc(n);
      size_t m = n;
      memcpy(x, data, n);
      if (i & 1) m = 32 + rand() % (n - 32);
      else
        for (int j = 0; j < 1 + i / 20; j++) x[32 + rand() % (n - 32)] ^= 1 << rand() % 8;
      VkPipelineCache c3 = pcache(x, m);
      if (i < 20) {  // most of the changes give wrong code, that must not run
        VkPipeline t;
        CK(mk(k, c3, 0, salt, &t, &hit));
        vkDestroyPipeline(dev, t, 0);
      }
      vkDestroyPipelineCache(dev, c3, 0);
      free(x);
      done++;
    }
    snprintf(d, sizeof d, "%s: %d caches with wrong data", kn[k], done);
    res("pcache-wrong", 0, d);
    for (int i = 0; i < 5 + !!k; i++) vkDestroyPipeline(dev, p[i], 0);
    vkDestroyPipelineCache(dev, c, 0);
    vkDestroyPipelineCache(dev, c2, 0);
    free(data);
  }
  buf_free(&b);
  buf_free(&vb);
}

// ---- memory that is cached on the CPU
static double rd(const void* p, size_t n, uint32_t* x) {
  const volatile uint64_t* w = p;
  uint64_t s = 0;
  double t = now();
  for (size_t i = 0; i < n / 8; i++) s += w[i];
  t = now() - t;
  *x = s ^ s >> 32;
  return n / t * 1e-3;  // MB/s
}
static void copy(Buf* d, Buf* s, VkDeviceSize o, VkDeviceSize n) {
  begin();
  barrier();
  vkCmdCopyBuffer(cb, s->b, d->b, 1, &(VkBufferCopy){o, o, n});
  end();
}
static void t_cached(void) {
  const uint32_t want = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
  int ty = mtype(-1u, want), coh = ty >= 0 && mp.memoryTypes[ty].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  if (ty < 0) {
    skip("cached", "no memory type is HOST_CACHED");
    return;
  }
  char d[200];
  const size_t n = 4 << 20, nw = n / 4;
  VkPhysicalDeviceProperties2 pr = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
  vkGetPhysicalDeviceProperties2(pd, &pr);
  size_t at = pr.properties.limits.nonCoherentAtomSize;
  Buf a = buf(n), c = buf_t(n, ty);
  uint32_t *pa = a.p, *pc = c.p;
  VkMappedMemoryRange all = {VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, 0, c.m, 0, VK_WHOLE_SIZE};
  int bad_w = 0, bad_r = 0, bad_p = 0;
  for (uint32_t k = 1; k < 9; k++) {
    // the CPU writes, the GPU reads
    for (size_t i = 0; i < nw; i++) pc[i] = i * 2654435761u + k;
    CK(vkFlushMappedMemoryRanges(dev, 1, &all));
    copy(&a, &c, 0, n);
    for (size_t i = 0; i < nw; i++) bad_w += pa[i] != (uint32_t)(i * 2654435761u + k);
    // the GPU writes, the CPU reads: the old data is in its caches
    for (size_t i = 0; i < nw; i++) pa[i] = i * 40503u ^ k << 20;
    copy(&c, &a, 0, n);
    CK(vkInvalidateMappedMemoryRanges(dev, 1, &all));
    for (size_t i = 0; i < nw; i++) bad_r += pc[i] != (uint32_t)(i * 40503u ^ k << 20);
    // only a part, between parts that the CPU has written and not flushed
    size_t o = at * (k * 37), m = at * (k * 5);
    for (size_t i = 0; i < nw; i++) pa[i] = ~i;
    memset((char*)pc + o - at, 0x11, at);
    memset((char*)pc + o + m, 0x22, at);
    copy(&c, &a, o, m);
    CK(vkInvalidateMappedMemoryRanges(
        dev, 1, &(VkMappedMemoryRange){VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, 0, c.m, o, m}));
    for (size_t i = o / 4; i < (o + m) / 4; i++) bad_p += pc[i] != (uint32_t)~i;
    for (size_t i = 0; i < at; i++)
      bad_p += ((uint8_t*)pc)[o - at + i] != 0x11 || ((uint8_t*)pc)[o + m + i] != 0x22;
  }
  uint32_t x, y;
  double ra = rd(a.p, n, &x), rc = rd(c.p, n, &y);
  rc = rd(c.p, n, &y);
  snprintf(d, sizeof d, "type %d%s: %d wrong for the GPU, %d for the CPU, %d in parts; reads %.0f MB/s, not cached %.0f",
           ty, coh ? " (coherent)" : "", bad_w, bad_r, bad_p, rc, ra);
  res("cached", !nogpu && (bad_w || bad_r || bad_p), d);
  buf_free(&a);
  buf_free(&c);
}

// ---- several draws in a command
static void t_multi(void) {
  static Img im;
  if (!im.i)
    im = image(VK_FORMAT_R8G8B8A8_UINT, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, 0);
  Buf vb = buf(1024 * 4), ib = buf(1024 * 4);
  for (int i = 0; i < 1024; i++) {
    ((uint32_t*)vb.p)[i] = i;
    ((uint32_t*)ib.p)[i] = i % 6;  // vertex = vertexOffset + 0..5
  }
  Pso* s = pso(multi_vert, sizeof multi_vert, multi_frag, sizeof multi_frag);
  s->f[0] = VK_FORMAT_R8G8B8A8_UINT;
  s->vb[0].stride = 4;
  s->va[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32_UINT, 0};
  s->vi.vertexAttributeDescriptionCount = 1;
  VkPipeline p = pipe_(s);
  free(s);
  static const char* kn[] = {"draws one by one",     "indexed draws one by one",      "vkCmdDrawMultiEXT",
                             "vkCmdDrawMultiIndexedEXT", "the same with pVertexOffset"};
  for (int k = 0; k < 5; k++) {
    if (k > 1 && !vkCmdDrawMultiEXT) {
      skip("multi-draw", kn[k]);
      continue;
    }
    enum { N = 40 };
    struct {
      VkMultiDrawInfoEXT d;
      uint32_t pad;
    } md[N];
    struct {
      VkMultiDrawIndexedInfoEXT d;
      uint32_t pad[3];
    } mi[N];
    uint32_t want[256] = {0};
    begin();
    general(im.i);
    rbegin(0, im.v, 0);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
    vkCmdBindVertexBuffers(cb, 0, 1, &vb.b, &(VkDeviceSize){0});
    vkCmdBindIndexBuffer(cb, ib.b, 0, VK_INDEX_TYPE_UINT32);
    // cells: the first draws, two instances of each, then a command after them
    for (int i = 0; i < N; i++) {
      uint32_t base = (i * 7) % 60, cnt = i % 9 == 4 ? 0 : 6, fi = (i % 5) * 6;
      md[i].d = (VkMultiDrawInfoEXT){base, cnt};
      mi[i].d = (VkMultiDrawIndexedInfoEXT){fi, cnt, k == 4 ? -77 : (int32_t)base};
      if (k < 2) {
        uint32_t ni = i % 11 == 3 ? 0 : 1;
        if (k) vkCmdDrawIndexed(cb, cnt, ni, fi, base, i);
        else vkCmdDraw(cb, cnt, ni, base, i);
        if (cnt && ni) want[i] = 0 | base << 8 | i << 16 | 1u << 24;
      }
    }
    if (k > 1) {
      // a command draws its N draws in the same cells: one at a time is visible, so the instances
      // of the commands tell the cells, and the last draw of each command wins
      int32_t vo = 31;
      for (int c = 0; c < 200; c++) {
        uint32_t cnt = c % N + 1, o = c / N ? 0 : 0;
        if (k == 2) vkCmdDrawMultiEXT(cb, cnt, &md[o].d, 1, c, sizeof md[0]);
        else vkCmdDrawMultiIndexedEXT(cb, cnt, &mi[o].d, 1, c, sizeof mi[0], k == 4 ? &vo : 0);
        uint32_t l = cnt - 1;
        while (l % 9 == 4) l--;
        want[c] = l | (k == 4 ? (uint32_t)vo : md[l].d.firstVertex) << 8 | c << 16 | 1u << 24;
      }
      // no draws, and no instances
      if (k == 2) {
        vkCmdDrawMultiEXT(cb, 0, 0, 1, 210, 0);
        vkCmdDrawMultiEXT(cb, 3, &md[0].d, 0, 211, sizeof md[0]);
      } else {
        vkCmdDrawMultiIndexedEXT(cb, 0, 0, 1, 210, 0, 0);
        vkCmdDrawMultiIndexedEXT(cb, 3, &mi[0].d, 0, 211, sizeof mi[0], 0);
      }
      // gl_DrawID has to be 0 again
      vkCmdDraw(cb, 6, 1, 12, 220);
      want[220] = 0 | 12 << 8 | 220 << 16 | 1u << 24;
    }
    vkCmdEndRendering(cb);
    readback(im.i);
    end();
    int bad = 0;
    char d[200] = "", *e = d;
    e += sprintf(e, "%s", kn[k]);
    for (int c = 0; c < 256; c++)
      for (int j = 0; j < 16; j++) {
        uint32_t g = px(c % 16 * 4 + j % 4, c / 16 * 4 + j / 4);
        if (g != want[c] && !bad++) sprintf(e, ": cell %d has %08x, not %08x", c, g, want[c]);
      }
    res("multi-draw", !nogpu && bad, d);
  }
  vkDestroyPipeline(dev, p, 0);
  buf_free(&vb);
  buf_free(&ib);
}

// ---- reading the attachment in the order of the primitives
static void t_order(void) {
  static VkPhysicalDeviceRasterizationOrderAttachmentAccessFeaturesEXT f = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_FEATURES_EXT};
  if (has("VK_EXT_rasterization_order_attachment_access"))
    vkGetPhysicalDeviceFeatures2(pd, &(VkPhysicalDeviceFeatures2){VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f});
  if (!f.rasterizationOrderColorAttachmentAccess || !has("VK_KHR_dynamic_rendering_local_read")) {
    skip("order", "no rasterizationOrderColorAttachmentAccess");
    return;
  }
  Img im = image(VK_FORMAT_R32_UINT, 1,
                 VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                     VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT,
                 0);
  VkDescriptorSetLayoutBinding lb = {0, VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1, VK_SHADER_STAGE_FRAGMENT_BIT};
  VkDescriptorSetLayout sl;
  CK(vkCreateDescriptorSetLayout(
      dev, &(VkDescriptorSetLayoutCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 1, &lb}, 0,
      &sl));
  VkPipelineLayout pl;
  CK(vkCreatePipelineLayout(
      dev, &(VkPipelineLayoutCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, &sl}, 0, &pl));
  VkDescriptorPool dp;
  CK(vkCreateDescriptorPool(
      dev,
      &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1,
                                    .pPoolSizes =
                                        &(VkDescriptorPoolSize){VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1}},
      0, &dp));
  VkDescriptorSet ds;
  CK(vkAllocateDescriptorSets(
      dev, &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, dp, 1, &sl}, &ds));
  vkUpdateDescriptorSets(dev, 1,
                         &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, ds, 0, 0, 1,
                                                 VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,
                                                 &(VkDescriptorImageInfo){0, im.v, VK_IMAGE_LAYOUT_GENERAL}},
                         0, 0);
  Pso* s = pso(color_vert, sizeof color_vert, order_frag, sizeof order_frag);
  s->f[0] = VK_FORMAT_R32_UINT;
  s->gp.layout = pl;
  s->cs.flags = VK_PIPELINE_COLOR_BLEND_STATE_CREATE_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_BIT_EXT;
  VkPipeline p = pipe_(s);
  free(s);
  enum { N = 60 };
  Buf vb = buf(N * 6 * sizeof(Vtx));
  static uint32_t want[SZ][SZ];
  memset(want, 0, sizeof want);
  srand(5);
  for (int i = 0; i < N; i++) {
    int x0 = rand() % 40, y0 = rand() % 40, x1 = x0 + 1 + rand() % (SZ - x0), y1 = y0 + 1 + rand() % (SZ - y0);
    uint32_t c = 1 + rand() % 255;
    quad((Vtx*)vb.p + 6 * i, x0, y0, x1, y1, c);
    for (int y = y0; y < y1 && y < SZ; y++)
      for (int x = x0; x < x1 && x < SZ; x++) want[y][x] = want[y][x] * 31 + c;
  }
  // in one draw, and in one draw for each rectangle, without barriers
  for (int k = 0; k < 2; k++) {
    begin();
    general(im.i);
    rbegin(0, im.v, 0);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pl, 0, 1, &ds, 0, 0);
    vkCmdBindVertexBuffers(cb, 0, 1, &vb.b, &(VkDeviceSize){0});
    if (!k) vkCmdDraw(cb, 6 * N, 1, 0, 0);
    else
      for (int i = 0; i < N; i++) vkCmdDraw(cb, 6, 1, 6 * i, 0);
    vkCmdEndRendering(cb);
    readback(im.i);
    end();
    int bad = 0;
    for (int y = 0; y < SZ; y++)
      for (int x = 0; x < SZ; x++) bad += px(x, y) != want[y][x];
    char d[100];
    snprintf(d, sizeof d, "%s: %d wrong pixels", k ? "60 draws" : "one draw", bad);
    res("order", !nogpu && bad, d);
  }
  vkDestroyPipeline(dev, p, 0);
  buf_free(&vb);
}

// ---- dynamic states
// Random states, in pipelines that have them and in one pipeline where all of them are dynamic. The
// results have to be the same. The dynamic one only sets what changes between the draws.
static VkPhysicalDeviceExtendedDynamicState3FeaturesEXT fd3 = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_3_FEATURES_EXT};
static VkPhysicalDeviceExtendedDynamicState2FeaturesEXT fd2 = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_2_FEATURES_EXT};
static VkPhysicalDeviceVertexInputDynamicStateFeaturesEXT fvi = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_INPUT_DYNAMIC_STATE_FEATURES_EXT};
static VkPhysicalDeviceDepthClipControlFeaturesEXT fcc = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_CONTROL_FEATURES_EXT};
static VkPhysicalDeviceDepthClipEnableFeaturesEXT fce = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_ENABLE_FEATURES_EXT};
static VkPhysicalDeviceProvokingVertexFeaturesEXT fpv = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROVOKING_VERTEX_FEATURES_EXT};
static VkPhysicalDeviceLineRasterizationFeaturesEXT fli = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES_EXT};
static VkPhysicalDeviceVertexAttributeDivisorFeaturesEXT fdv = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_FEATURES_EXT};
static VkPhysicalDeviceFeatures2 v10 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
enum { S_TOPO, S_CULL, S_FRONT, S_BIAS, S_LOGE, S_LOG, S_BLE, S_EQ, S_MASK, S_POLY, S_LMODE, S_STIP, S_CLAMP, S_CLIP,
       S_PROV, S_NEG, S_VI, S_STEN, S_DCMP, S_DWR, S_N };
static const char* const sn[S_N] = {"topology", "cull mode", "front face", "depth bias", "logic op enable",
                                    "logic op", "blend enable", "blend equation", "write mask", "polygon mode",
                                    "line mode", "stipple", "depth clamp", "depth clip", "provoking vertex",
                                    "OpenGL depth", "vertex input", "stencil test", "depth compare", "depth write"};
static const VkDynamicState sd[S_N] = {VK_DYNAMIC_STATE_PRIMITIVE_TOPOLOGY, VK_DYNAMIC_STATE_CULL_MODE,
    VK_DYNAMIC_STATE_FRONT_FACE, VK_DYNAMIC_STATE_DEPTH_BIAS_ENABLE, VK_DYNAMIC_STATE_LOGIC_OP_ENABLE_EXT,
    VK_DYNAMIC_STATE_LOGIC_OP_EXT, VK_DYNAMIC_STATE_COLOR_BLEND_ENABLE_EXT,
    VK_DYNAMIC_STATE_COLOR_BLEND_EQUATION_EXT, VK_DYNAMIC_STATE_COLOR_WRITE_MASK_EXT,
    VK_DYNAMIC_STATE_POLYGON_MODE_EXT, VK_DYNAMIC_STATE_LINE_RASTERIZATION_MODE_EXT,
    VK_DYNAMIC_STATE_LINE_STIPPLE_ENABLE_EXT, VK_DYNAMIC_STATE_DEPTH_CLAMP_ENABLE_EXT,
    VK_DYNAMIC_STATE_DEPTH_CLIP_ENABLE_EXT, VK_DYNAMIC_STATE_PROVOKING_VERTEX_MODE_EXT,
    VK_DYNAMIC_STATE_DEPTH_CLIP_NEGATIVE_ONE_TO_ONE_EXT, VK_DYNAMIC_STATE_VERTEX_INPUT_EXT,
    VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE, VK_DYNAMIC_STATE_DEPTH_COMPARE_OP, VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE};
typedef struct { uint32_t v[S_N]; } St;
static uint32_t seed_ = 1;
static uint32_t rnd_(void) {
  seed_ = seed_ * 1103515245u + 12345;
  return seed_ >> 12;
}
static int can(int s) {
  switch (s) {
    case S_TOPO: case S_CULL: case S_FRONT: case S_BIAS: case S_STEN: case S_DCMP: case S_DWR: return 1;
    case S_LOGE: return v10.features.logicOp && fd3.extendedDynamicState3LogicOpEnable;
    case S_LOG: return v10.features.logicOp && fd2.extendedDynamicState2LogicOp;
    case S_BLE: return fd3.extendedDynamicState3ColorBlendEnable;
    case S_EQ: return fd3.extendedDynamicState3ColorBlendEquation;
    case S_MASK: return fd3.extendedDynamicState3ColorWriteMask;
    case S_POLY: return v10.features.fillModeNonSolid && fd3.extendedDynamicState3PolygonMode;
    case S_LMODE: return fli.rectangularLines && fli.bresenhamLines && fd3.extendedDynamicState3LineRasterizationMode;
    case S_STIP: return fli.stippledRectangularLines && fli.stippledBresenhamLines &&
                        fd3.extendedDynamicState3LineStippleEnable;
    case S_CLAMP: return v10.features.depthClamp && fd3.extendedDynamicState3DepthClampEnable;
    case S_CLIP: return fce.depthClipEnable && fd3.extendedDynamicState3DepthClipEnable;
    case S_PROV: return fpv.provokingVertexLast && fd3.extendedDynamicState3ProvokingVertexMode;
    case S_NEG: return fcc.depthClipControl && fd3.extendedDynamicState3DepthClipNegativeOneToOne;
    case S_VI: return fvi.vertexInputDynamicState && fdv.vertexAttributeInstanceRateDivisor;
  }
  return 0;
}
static uint32_t rstate(int s) {
  uint32_t r = rnd_();
  switch (s) {
    case S_TOPO: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST + r % 3;
    case S_CULL: return r % 5 ? r % 3 : 3;
    case S_LOGE: return r % 4 == 0;
    case S_LOG: return r % 16;
    case S_EQ: return r;
    case S_MASK: return r % 2 ? 255 : r >> 4 & 255;
    case S_POLY: return r % 2 ? 0 : r / 2 % 3;
    case S_LMODE: return r % 3;
    case S_VI: return r;
    case S_DCMP: return r % 2 ? VK_COMPARE_OP_ALWAYS : r / 2 % 8;
    default: return r & 1;
  }
}
static VkColorBlendEquationEXT equation(uint32_t r) {
  return (VkColorBlendEquationEXT){r % 10, r / 10 % 10, r / 100 % 5, r / 1000 % 10, r / 10000 % 10, r / 100000 % 5};
}
static VkColorBlendEquationEXT equation2(uint32_t r) { return equation(r * 31 + 7); }
// other ways to read the same buffer
static void layout_(uint32_t r, VkVertexInputBindingDescription2EXT* b, VkVertexInputAttributeDescription2EXT* a) {
  static const VkFormat cf[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_SNORM,
                                VK_FORMAT_R16G16_UNORM, VK_FORMAT_R8_UNORM, VK_FORMAT_A2B10G10R10_UNORM_PACK32,
                                VK_FORMAT_R32G32_SFLOAT, VK_FORMAT_R16_UNORM};
  for (int i = 0; i < 2; i++)
    b[i] = (VkVertexInputBindingDescription2EXT){VK_STRUCTURE_TYPE_VERTEX_INPUT_BINDING_DESCRIPTION_2_EXT, 0, i,
                                                 sizeof(Vtx), 0, 1};
  for (int i = 0; i < 4; i++)
    a[i] = (VkVertexInputAttributeDescription2EXT){VK_STRUCTURE_TYPE_VERTEX_INPUT_ATTRIBUTE_DESCRIPTION_2_EXT, 0, i,
                                                   i & r & 1, VK_FORMAT_R32G32_SFLOAT, offsetof(Vtx, pos)};
  a[1].format = cf[r / 2 % 8];
  a[1].offset = offsetof(Vtx, col);
  a[2].offset = offsetof(Vtx, off);
  a[3].format = VK_FORMAT_R32_SFLOAT;
  a[3].offset = offsetof(Vtx, z);
  if (r / 16 % 3 == 0) {  // the colour comes from the instance
    a[1].binding = 1;
    a[3].binding = 1;
    b[1].inputRate = VK_VERTEX_INPUT_RATE_INSTANCE;
    b[1].divisor = r / 64 % 3 + 1;
    b[1].stride = sizeof(Vtx) * (r / 256 % 3);
  }
}
static VkPipeline dpipe(const St* st, const uint8_t* dynamic, VkPrimitiveTopology class_) {
  Pso* s = calloc(1, sizeof *s);
  Pso* t = pso(dyn_vert, sizeof dyn_vert, dyn_frag, sizeof dyn_frag);
  *s = *t;  // t has the pointers
  VkVertexInputBindingDescription2EXT b[2];
  VkVertexInputAttributeDescription2EXT a[4];
  layout_(st->v[S_VI], b, a);
  for (int i = 0; i < 2; i++)
    t->vb[i] = (VkVertexInputBindingDescription){b[i].binding, b[i].stride, b[i].inputRate};
  for (int i = 0; i < 4; i++)
    t->va[i] = (VkVertexInputAttributeDescription){a[i].location, a[i].binding, a[i].format, a[i].offset};
  VkVertexInputBindingDivisorDescriptionEXT dd = {1, b[1].divisor};
  VkPipelineVertexInputDivisorStateCreateInfoEXT di = {
      VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_DIVISOR_STATE_CREATE_INFO_EXT, 0, b[1].inputRate, &dd};
  t->vi.vertexBindingDescriptionCount = 2;
  if (di.vertexBindingDivisorCount) t->vi.pNext = &di;
  t->ia.topology = dynamic[S_TOPO] ? class_ : st->v[S_TOPO];
  t->rs.cullMode = st->v[S_CULL];
  t->rs.frontFace = st->v[S_FRONT];
  t->rs.depthBiasEnable = st->v[S_BIAS];
  t->rs.depthBiasConstantFactor = 1 << 21;
  t->rs.polygonMode = st->v[S_POLY];
  t->rs.depthClampEnable = st->v[S_CLAMP];
  VkPipelineRasterizationLineStateCreateInfoEXT li = {
      VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_LINE_STATE_CREATE_INFO_EXT, 0, st->v[S_LMODE], st->v[S_STIP], 2, 0x5a3c};
  VkPipelineRasterizationDepthClipStateCreateInfoEXT ci = {
      VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_DEPTH_CLIP_STATE_CREATE_INFO_EXT, 0, 0, st->v[S_CLIP]};
  VkPipelineRasterizationProvokingVertexStateCreateInfoEXT pi = {
      VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_PROVOKING_VERTEX_STATE_CREATE_INFO_EXT, 0, st->v[S_PROV]};
  const void** pn = &t->rs.pNext;
  if (can(S_LMODE)) *pn = &li, pn = &li.pNext;
  if (can(S_CLIP)) *pn = &ci, pn = &ci.pNext;
  if (can(S_PROV)) *pn = &pi, pn = &pi.pNext;
  VkPipelineViewportDepthClipControlCreateInfoEXT ni = {
      VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_DEPTH_CLIP_CONTROL_CREATE_INFO_EXT, 0, st->v[S_NEG]};
  if (can(S_NEG)) t->vs.pNext = &ni;
  t->cs.logicOpEnable = st->v[S_LOGE];
  t->cs.logicOp = st->v[S_LOG];
  t->cs.attachmentCount = 2;
  t->ri.colorAttachmentCount = 2;
  t->ri.depthAttachmentFormat = t->ri.stencilAttachmentFormat = VK_FORMAT_D32_SFLOAT_S8_UINT;
  for (int i = 0; i < 2; i++) {
    VkColorBlendEquationEXT e = i ? equation2(st->v[S_EQ]) : equation(st->v[S_EQ]);
    memcpy(&t->ba[i].srcColorBlendFactor, &e, sizeof e);
    t->ba[i].blendEnable = st->v[S_BLE];
    t->ba[i].colorWriteMask = st->v[S_MASK] >> 4 * i & 15;
  }
  VkPipelineDepthStencilStateCreateInfo ds = {
      VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, 0, 0, 1, st->v[S_DWR], st->v[S_DCMP], 0,
      st->v[S_STEN],
      // each face has other operations
      {VK_STENCIL_OP_INVERT, VK_STENCIL_OP_INCREMENT_AND_WRAP, VK_STENCIL_OP_KEEP, VK_COMPARE_OP_NOT_EQUAL, 3, 255, 1},
      {VK_STENCIL_OP_KEEP, VK_STENCIL_OP_DECREMENT_AND_WRAP, VK_STENCIL_OP_INVERT, VK_COMPARE_OP_LESS, 7, 127, 2}};
  t->gp.pDepthStencilState = &ds;
  for (int i = 0; i < S_N; i++)
    if (dynamic[i]) t->dy[t->ds.dynamicStateCount++] = sd[i];
  if (dynamic[S_VI]) t->gp.pVertexInputState = 0;
  VkPipeline p = pipe_(t);
  free(s);
  free(t);
  return p;
}
static void dset(int s, uint32_t v) {
  switch (s) {
    case S_TOPO: vkCmdSetPrimitiveTopology(cb, v); break;
    case S_CULL: vkCmdSetCullMode(cb, v); break;
    case S_FRONT: vkCmdSetFrontFace(cb, v); break;
    case S_BIAS: vkCmdSetDepthBiasEnable(cb, v); break;
    case S_LOGE: vkCmdSetLogicOpEnableEXT(cb, v); break;
    case S_LOG: vkCmdSetLogicOpEXT(cb, v); break;
    case S_BLE: vkCmdSetColorBlendEnableEXT(cb, 0, 2, (VkBool32[]){v, v}); break;
    case S_EQ: vkCmdSetColorBlendEquationEXT(cb, 0, 2, (VkColorBlendEquationEXT[]){equation(v), equation2(v)}); break;
    case S_MASK: vkCmdSetColorWriteMaskEXT(cb, 0, 2, (VkColorComponentFlags[]){v & 15, v >> 4}); break;
    case S_POLY: vkCmdSetPolygonModeEXT(cb, v); break;
    case S_LMODE: vkCmdSetLineRasterizationModeEXT(cb, v); break;
    case S_STIP: vkCmdSetLineStippleEnableEXT(cb, v); break;
    case S_CLAMP: vkCmdSetDepthClampEnableEXT(cb, v); break;
    case S_CLIP: vkCmdSetDepthClipEnableEXT(cb, v); break;
    case S_PROV: vkCmdSetProvokingVertexModeEXT(cb, v); break;
    case S_NEG: vkCmdSetDepthClipNegativeOneToOneEXT(cb, v); break;
    case S_STEN: vkCmdSetStencilTestEnable(cb, v); break;
    case S_DCMP: vkCmdSetDepthCompareOp(cb, v); break;
    case S_DWR: vkCmdSetDepthWriteEnable(cb, v); break;
    case S_VI: {
      VkVertexInputBindingDescription2EXT b[2];
      VkVertexInputAttributeDescription2EXT a[4];
      layout_(v, b, a);
      vkCmdSetVertexInputEXT(cb, 2, b, 4, a);
    }
  }
}
#define DS_ (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)
static Img dimg(void) {
  Img r;
  CK(vkCreateImage(dev,
                   &(VkImageCreateInfo){VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
                                        .format = VK_FORMAT_D32_SFLOAT_S8_UINT, .extent = {SZ, SZ, 1}, .mipLevels = 1,
                                        .arrayLayers = 1, .samples = 1,
                                        .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                                                 VK_IMAGE_USAGE_TRANSFER_SRC_BIT},
                   0, &r.i));
  VkMemoryRequirements mr;
  vkGetImageMemoryRequirements(dev, r.i, &mr);
  VkDeviceMemory m;
  CK(vkAllocateMemory(
      dev, &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size, mtype(mr.memoryTypeBits, 0)}, 0,
      &m));
  CK(vkBindImageMemory(dev, r.i, m, 0));
  CK(vkCreateImageView(dev,
                       &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = r.i,
                                                .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = VK_FORMAT_D32_SFLOAT_S8_UINT,
                                                .subresourceRange = {DS_, 0, 1, 0, 1}},
                       0, &r.v));
  return r;
}
static Img di[3];
static void dbegin(void) {
  if (!di[0].i) {
    for (int i = 0; i < 2; i++)
      di[i] = image(VK_FORMAT_R8G8B8A8_UNORM, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                    0);
    di[2] = dimg();
  }
  VkRenderingAttachmentInfo at[3];
  for (int i = 0; i < 3; i++) {
    at[i] = (VkRenderingAttachmentInfo){VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = di[i].v,
                                        .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                        .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
    if (i == 2) at[i].clearValue.depthStencil.depth = 1;
    else at[i].clearValue.color = (VkClearColorValue){{0.2f, 0.4f, 0.6f, 0.8f}};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, 0, 0, 0, 1,
                         &(VkImageMemoryBarrier){VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0,
                                                 VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
                                                 VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, -1u, -1u, di[i].i,
                                                 {i == 2 ? DS_ : VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                                                  0, 1}});
  }
  vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, 0, 0, {{0, 0}, {SZ, SZ}}, 1, 0, 2, at,
                                             &at[2], &at[2]});
}
static void dend(uint32_t* out) {  // the three images
  static Buf b;
  if (!b.b) b = buf(SZ * SZ * 12);
  vkCmdEndRendering(cb);
  barrier();
  for (int i = 0; i < 3; i++)
    vkCmdCopyImageToBuffer(
        cb, di[i].i, VK_IMAGE_LAYOUT_GENERAL, b.b, 1,
        &(VkBufferImageCopy){.bufferOffset = i * SZ * SZ * 4,
                             .imageSubresource = {i == 2 ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT, 0, 0,
                                                  1},
                             .imageExtent = {SZ, SZ, 1}});
  end();
  memcpy(out, b.p, SZ * SZ * 12);
}
static uint32_t ia_[SZ * SZ * 3], ib_[SZ * SZ * 3];
// n draws with a pipeline for each one, or with the dynamic one
static void ddraw(const VkPipeline* p, int dynamic, const St* st, const uint8_t* mask, int n, VkBuffer vb) {
  begin();
  dbegin();
  vkCmdBindVertexBuffers(cb, 0, 2, (VkBuffer[]){vb, vb}, (VkDeviceSize[]){0, 0});
  if (dynamic) vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p[0]);
  for (int i = 0; i < n; i++) {
    if (!dynamic) vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p[i]);
    else
      for (int j = 0; j < S_N; j++)
        if (mask[j] && (!i || st[i].v[j] != st[i - 1].v[j])) dset(j, st[i].v[j]);
    float zk[4] = {(i * 7 % 11) / 5.f - 0.6f, (i % 5 - 2) * 0.3f, 1, 0};
    vkCmdPushConstants(cb, pl0, VK_SHADER_STAGE_ALL, 0, 16, zk);
    vkCmdDraw(cb, 6 + i % 3 * 3, 1 + i % 4, i * 5 % 40, i % 7);
    if (i == 12)  // the clears of the driver share the state
      vkCmdClearAttachments(cb, 1, &(VkClearAttachment){VK_IMAGE_ASPECT_DEPTH_BIT, 0, {.depthStencil = {0.7f, 0}}}, 1,
                            &(VkClearRect){{{8, 8}, {40, 30}}, 0, 1});
  }
  dend(dynamic ? ib_ : ia_);
}
static void t_dyn(void) {
  int any = 0;
  uint8_t on[S_N], none[S_N] = {0};
  char d[300];
  for (int i = 0; i < S_N; i++) any += on[i] = can(i);
  if (any <= 7) {
    skip("dynamic", "only the states of Vulkan 1.3");
    return;
  }
  enum { D = 24, NV = 64 };
  Buf vb = buf(NV * sizeof(Vtx));
  Vtx* v = vb.p;
  for (int i = 0; i < NV; i++)
    v[i] = (Vtx){{(rnd_() % 1800) / 1000.f - 0.9f, (rnd_() % 1800) / 1000.f - 0.9f},
                 {rnd_(), rnd_(), rnd_(), rnd_()},
                 {(rnd_() % 100) / 1000.f, (rnd_() % 100) / 1000.f},
                 (rnd_() % 100) / 100.f};
  // one state alone, then all of them together
  for (int k = 0; k <= S_N; k++) {
    if (k < S_N && !can(k)) {
      printf("SKIP dynamic        %s\n", sn[k]);
      continue;
    }
    int rounds = k < S_N ? 2 : 12, bad = 0, lit = 0;
    double ts = 0, td = 0;
    for (int r = 0; r < rounds; r++) {
      St st[D];
      VkPipeline sp[D], dp;
      uint8_t mask[S_N] = {0};
      St base = {{0}};
      for (int i = 0; i < S_N; i++) {
        // states that make the one of the test visible
        base.v[i] = 0;
        mask[i] = k == S_N ? on[i] : i == k;
      }
      base.v[S_TOPO] = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
      base.v[S_CLIP] = 1;
      base.v[S_MASK] = 255;
      base.v[S_EQ] = 6 + 70 + 600 * 0;
      base.v[S_VI] = 1 + 16;
      base.v[S_LOG] = VK_LOGIC_OP_XOR;
      base.v[S_DCMP] = VK_COMPARE_OP_LESS_OR_EQUAL;
      base.v[S_DWR] = 1;
      if (k == S_CULL || k == S_FRONT) base.v[S_STEN] = r % 2;
      if (k == S_EQ) base.v[S_BLE] = 1;
      if (k == S_LOG) base.v[S_LOGE] = 1;
      if (k == S_LMODE || k == S_STIP) base.v[S_POLY] = can(S_POLY) ? 1 : 0;
      if (k == S_STIP) base.v[S_LMODE] = 1 + r % 2;
      for (int i = 0; i < D; i++) {
        st[i] = i ? st[i - 1] : base;
        for (int j = 0; j < S_N; j++)
          if (mask[j] && (!i || k < S_N || rnd_() % 4 == 0)) st[i].v[j] = rstate(j);
      }
      double t0 = now();
      for (int i = 0; i < D; i++) sp[i] = dpipe(&st[i], none, 0);
      ts += now() - t0;
      dp = dpipe(&base, mask, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
      for (int m = 0; m < 2; m++) {
        t0 = now();
        ddraw(m ? &dp : sp, m, st, mask, D, vb.b);
        if (m) td += now() - t0;
      }
      int e = 0;
      for (int i = 0; i < SZ * SZ * 3; i++) e += ia_[i] != ib_[i], lit += ia_[i] != ia_[0];
      if (e && !bad && !nogpu) {
        int f = 0;
        while (ia_[f] == ib_[f]) f++;
        printf("   round %d: %d values differ, the first in image %d at %d,%d: %08x, dynamic %08x\n", r, e,
               f / (SZ * SZ), f % SZ, f / SZ % SZ, ia_[f], ib_[f]);
        for (int n = 1; n <= D; n++) {
          ddraw(sp, 0, st, mask, n, vb.b);
          ddraw(&dp, 1, st, mask, n, vb.b);
          if (!memcmp(ia_, ib_, sizeof ia_)) continue;
          printf("   the first draw with a difference is %d, and it changed:", n - 1);
          for (int j = 0; j < S_N; j++)
            if (n > 1 && st[n - 1].v[j] != st[n - 2].v[j]) printf(" %s,", sn[j]);
          printf("\n   its state:");
          for (int j = 0; j < S_N; j++) printf(" %s %u,", sn[j], st[n - 1].v[j]);
          puts("");
          break;
        }
      }
      bad += e;
      for (int i = 0; i < D; i++) vkDestroyPipeline(dev, sp[i], 0);
      vkDestroyPipeline(dev, dp, 0);
    }
    snprintf(d, sizeof d, "%s: %d draws, %d values differ of %d, pipelines %.1f ms, dynamic draws %.1f ms",
             k < S_N ? sn[k] : "all together", rounds * D, bad, lit, ts, td);
    res("dynamic", !nogpu && (bad || !lit), d);
  }
  buf_free(&vb);
}
// ---- libraries of pipelines
static VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT fgl = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_FEATURES_EXT};
static const char* const split_n[] = {"", "4 parts", "2 parts", "the vertex input apart", "the shaders apart",
                                      "libraries of libraries"};
static VkDescriptorSetLayout dsl(uint32_t binding, VkDescriptorType t, VkShaderStageFlags st) {
  VkDescriptorSetLayout r;
  CK(vkCreateDescriptorSetLayout(
      dev, &(VkDescriptorSetLayoutCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 1,
                                              &(VkDescriptorSetLayoutBinding){binding, t, 1, st}},
      0, &r));
  return r;
}
static VkPipelineLayout indep(VkDescriptorSetLayout a, VkDescriptorSetLayout b, VkDescriptorSetLayout c,
                              VkDescriptorSetLayout d) {
  VkPipelineLayout r;
  CK(vkCreatePipelineLayout(
      dev, &(VkPipelineLayoutCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0,
                                         VK_PIPELINE_LAYOUT_CREATE_INDEPENDENT_SETS_BIT_EXT, 4,
                                         (VkDescriptorSetLayout[]){a, b, c, d}, 1,
                                         &(VkPushConstantRange){VK_SHADER_STAGE_ALL_GRAPHICS, 0, 16}},
      0, &r));
  return r;
}
// The layouts of the parts have different sets.
static void t_sets(void) {
  const VkDescriptorType ty[4] = {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                                  VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
  const uint32_t bind[4] = {0, 2, 0, 1};
  VkDescriptorSetLayout sl[4];
  VkDescriptorSet se[4];
  VkDescriptorPool po;
  Buf b = buf(4096);
  Img im = image(VK_FORMAT_R8G8B8A8_UNORM, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, 0);
  float* f = b.p;
  for (int i = 0; i < 4; i++)  // a quarter for each instance
    memcpy(f + 4 * i, (float[]){1, 1, i & 1 ? 0 : -1, i & 2 ? 0 : -1}, 16);
  memcpy(f + 256 + 64, (float[]){0, 0.2f, 0, 0}, 16);  // 1024, dynamic offset 256
  memcpy(f + 512 + 4, (float[]){0, 0, 0.4f, 0}, 16);
  CK(vkCreateDescriptorPool(dev,
                            &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, 0, 4, 3,
                                                          (VkDescriptorPoolSize[]){{ty[0], 2}, {ty[1], 1}, {ty[3], 1}}},
                            0, &po));
  for (int i = 0; i < 4; i++) {
    sl[i] = dsl(bind[i], ty[i], i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT);
    CK(vkAllocateDescriptorSets(
        dev, &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, po, 1, &sl[i]}, &se[i]));
    vkUpdateDescriptorSets(dev, 1,
                           &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, se[i], bind[i], 0, 1,
                                                   ty[i], 0, &(VkDescriptorBufferInfo){b.b, i * 1024 % 3072, 256}},
                           0, 0);
  }
  vkUpdateDescriptorSets(dev, 1,
                         &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, se[3], bind[3], 0, 1, ty[3],
                                                 0, &(VkDescriptorBufferInfo){b.b, 2048, 256}},
                         0, 0);
  VkPipelineLayout all = indep(sl[0], sl[1], sl[2], sl[3]);
  part_layout[0] = indep(sl[0], 0, 0, 0);
  part_layout[1] = indep(0, sl[1], sl[2], sl[3]);
  VkRenderPass rp;
  VkFramebuffer fb;
  CK(vkCreateRenderPass(
      dev,
      &(VkRenderPassCreateInfo){
          VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, 0, 0, 1,
          &(VkAttachmentDescription){0, VK_FORMAT_R8G8B8A8_UNORM, 1, VK_ATTACHMENT_LOAD_OP_CLEAR,
                                     VK_ATTACHMENT_STORE_OP_STORE, 0, 0, VK_IMAGE_LAYOUT_GENERAL,
                                     VK_IMAGE_LAYOUT_GENERAL},
          1,
          &(VkSubpassDescription){0, VK_PIPELINE_BIND_POINT_GRAPHICS, 0, 0, 1,
                                  &(VkAttachmentReference){0, VK_IMAGE_LAYOUT_GENERAL}}},
      0, &rp));
  CK(vkCreateFramebuffer(
      dev, &(VkFramebufferCreateInfo){VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, 0, 0, rp, 1, &im.v, SZ, SZ, 1}, 0,
      &fb));
  for (int k = 0; k < 12; k++) {
    const int m = k % 6, pass = k / 6;
    Pso* p = pso(sets_vert, sizeof sets_vert, sets_frag, sizeof sets_frag);
    p->vi.vertexBindingDescriptionCount = p->vi.vertexAttributeDescriptionCount = 0;
    p->ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    p->gp.layout = all;
    if (pass) p->gp.pNext = 0, p->gp.renderPass = rp;
    p->gp.pDepthStencilState = &(VkPipelineDepthStencilStateCreateInfo){
        VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    split = m;
    VkPipeline g = pipe_(p);
    split = 0;
    begin();
    general(im.i);
    if (pass)
      vkCmdBeginRenderPass(cb,
                           &(VkRenderPassBeginInfo){VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, 0, rp, fb,
                                                    {{0, 0}, {SZ, SZ}}, 1, &(VkClearValue){{{0}}}},
                           VK_SUBPASS_CONTENTS_INLINE);
    else rbegin(0, im.v, 0);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, all, 0, 4, se, 1, &(uint32_t){256});
    vkCmdPushConstants(cb, all, VK_SHADER_STAGE_ALL_GRAPHICS, 0, 16, (float[]){0.2f, 0.6f, 0, 0});
    vkCmdDraw(cb, 4, 4, 0, 0);
    if (pass) vkCmdEndRenderPass(cb);
    else vkCmdEndRendering(cb);
    readback(im.i);
    end();
    int bad = 0;
    for (int y = 0; y < SZ; y++)
      for (int x = 0; x < SZ; x++)
        bad += px(x, y) != (0x99663300u | 51 * (1 + (x >= SZ / 2) + 2 * (y >= SZ / 2)));
    char d[160];
    snprintf(d, sizeof d, "independent sets, %s, %s: %d wrong pixels, the first is %08x",
             pass ? "render pass" : "dynamic rendering", m ? split_n[m] : "not split", bad, px(0, 0));
    res("libraries", !nogpu && bad, d);
    vkDestroyPipeline(dev, g, 0);
    free_libs();
    free(p);
  }
  part_layout[0] = part_layout[1] = 0;
}
static void t_libs(void) {
  if (!fgl.graphicsPipelineLibrary) {
    skip("libraries", "no VK_EXT_graphics_pipeline_library");
    return;
  }
  enum { D = 12, NV = 64, R = 6 };
  uint8_t none[S_N] = {0};
  char d[200];
  Buf vb = buf(NV * sizeof(Vtx));
  Vtx* v = vb.p;
  for (int i = 0; i < NV; i++)
    v[i] = (Vtx){{(rnd_() % 1800) / 1000.f - 0.9f, (rnd_() % 1800) / 1000.f - 0.9f},
                 {rnd_(), rnd_(), rnd_(), rnd_()},
                 {(rnd_() % 100) / 1000.f, (rnd_() % 100) / 1000.f},
                 (rnd_() % 100) / 100.f};
  for (int m = 1; m <= 5; m++)
    for (int dy = 0; dy < 2; dy++) {
      int bad = 0, lit = 0;
      double t[2] = {0};
      for (int r = 0; r < R; r++) {
        St st[D];
        VkPipeline p[2][D] = {{0}};
        uint8_t mask[S_N] = {0};
        for (int j = 0; j < S_N; j++) mask[j] = dy && can(j) && rnd_() % 2;
        for (int i = 0; i < D; i++)
          for (int j = 0; j < S_N; j++) {
            st[i].v[j] = can(j) ? rstate(j) : j == S_CLIP;
            if (dy && i && !mask[j]) st[i].v[j] = st[0].v[j];
          }
        if (dy)  // the dynamic topology has to be of the class of the pipeline
          for (int i = 0; i < D; i++) st[i].v[S_TOPO] = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        // the linked ones first, because they would find the others in the cache
        for (int k = 2; k--;) {
          double t0 = now();
          split = k ? m : 0;
          for (int i = 0; i < (k && dy ? 1 : D); i++)
            p[k][i] = dpipe(&st[i], k && dy ? mask : none, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
          split = 0;
          t[k] += now() - t0;
        }
        ddraw(p[0], 0, st, mask, D, vb.b);
        if (dy) ddraw(p[1], 1, st, mask, D, vb.b);
        else {
          memcpy(ib_, ia_, sizeof ia_);
          ddraw(p[1], 0, st, mask, D, vb.b);
        }
        for (int i = 0; i < SZ * SZ * 3; i++) bad += ia_[i] != ib_[i], lit += ia_[i] != ia_[0];
        for (int i = 0; i < 2 * D; i++) vkDestroyPipeline(dev, p[i / D][i % D], 0);
        free_libs();
      }
      snprintf(d, sizeof d, "%s%s: %d values differ of %d, pipelines %.1f ms, linked %.1f ms", split_n[m],
               dy ? ", dynamic" : "", bad, lit, t[0], t[1]);
      res("libraries", !nogpu && (bad || !lit), d);
    }
  t_sets();
  buf_free(&vb);
}
// The OpenGL range of the depth, against the same depth calculated for the one of Vulkan
static void t_clip(void) {
  if (!can(S_NEG) || !can(S_CLIP) || !can(S_CLAMP)) {
    skip("depth-range", "no VK_EXT_depth_clip_control");
    return;
  }
  Buf vb = buf(6 * sizeof(Vtx));
  quad(vb.p, 2, 2, 62, 62, 0xff4080c0);
  uint8_t none[S_N] = {0};
  char d[200];
  for (int k = 0; k < 4; k++) {
    int bad = 0, lit = 0;
    float worst = 0;
    for (int i = 0; i < 12; i++) {
      for (int gl = 0; gl < 2; gl++) {
        St st = {{0}};
        st.v[S_TOPO] = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        st.v[S_MASK] = 255;
        st.v[S_DCMP] = VK_COMPARE_OP_LESS_OR_EQUAL;
        st.v[S_DWR] = 1;
        st.v[S_CLAMP] = k & 1;
        st.v[S_CLIP] = !(k & 2);
        st.v[S_NEG] = gl;
        VkPipeline p = dpipe(&st, none, 0);
        // the depth of OpenGL is from -1 to 1
        float zk[4] = {i * 0.25f - 1.6f, (i % 4 - 1.5f) * 0.5f, gl ? 1 : 0.5f, gl ? 0 : 0.5f};
        begin();
        dbegin();
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
        vkCmdBindVertexBuffers(cb, 0, 2, (VkBuffer[]){vb.b, vb.b}, (VkDeviceSize[]){0, 0});
        vkCmdPushConstants(cb, pl0, VK_SHADER_STAGE_ALL, 0, 16, zk);
        vkCmdDraw(cb, 6, 1, 0, 0);
        dend(gl ? ib_ : ia_);
        vkDestroyPipeline(dev, p, 0);
      }
      for (int j = 0; j < SZ * SZ; j++) {
        // the edge of the clipping can move by the precision of the interpolation
        float a = ((float*)ia_)[2 * SZ * SZ + j], b = ((float*)ib_)[2 * SZ * SZ + j];
        int in = ia_[j] != ia_[0] && ib_[j] != ib_[0];
        lit += in;
        bad += (ia_[j] != ia_[0]) != (ib_[j] != ib_[0]);
        if (in && fabsf(a - b) > worst) worst = fabsf(a - b);
      }
    }
    snprintf(d, sizeof d, "clamp %d, clip %d: %d of %d pixels, depth differs by %.6f", k & 1, !(k & 2), bad, lit, worst);
    res("depth-range", !nogpu && (bad * 200 > lit || worst > 2e-3f || !lit), d);
  }
  buf_free(&vb);
}

// ---- multisampled render to single sampled, against a render with a multisampled image and a resolve
static VkPhysicalDeviceMultisampledRenderToSingleSampledFeaturesEXT fms = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTISAMPLED_RENDER_TO_SINGLE_SAMPLED_FEATURES_EXT};
#define MSFLAG VK_IMAGE_CREATE_MULTISAMPLED_RENDER_TO_SINGLE_SAMPLED_BIT_EXT
typedef struct {
  VkFormat f[2];   // colour, depth and stencil
  int samples;     // of the render
  int load;        // the second render loads what the first one left
  int part;        // renders a part of the image
  int kind;        // of the view: 1 = second level and layer, 2 = two views at once
  int drop;        // doesn't store the depth
} Ms;
typedef struct {
  VkImage i;
  VkDeviceMemory m;
  VkImageView v;
} Mi;
enum { MT = 40, MSTEP = 3 };  // triangles for each step
static Buf msvb;
static VkImageAspectFlags asp(VkFormat f) {
  switch (f) {
    case VK_FORMAT_D16_UNORM:
    case VK_FORMAT_D32_SFLOAT: return VK_IMAGE_ASPECT_DEPTH_BIT;
    case VK_FORMAT_S8_UINT: return VK_IMAGE_ASPECT_STENCIL_BIT;
    case VK_FORMAT_D24_UNORM_S8_UINT:
    case VK_FORMAT_D32_SFLOAT_S8_UINT: return DS_;
    default: return VK_IMAGE_ASPECT_COLOR_BIT;
  }
}
static Mi msimg(const Ms* m, int ds, int samples) {
  const VkFormat f = m->f[ds];
  const int mip = samples == 1 && m->kind == 1, layers = m->kind ? 2 : 1;
  Mi r = {0};
  if (!f) return r;
  CK(vkCreateImage(
      dev,
      &(VkImageCreateInfo){VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .flags = samples == 1 && fms.multisampledRenderToSingleSampled ? MSFLAG : 0,
                           .imageType = VK_IMAGE_TYPE_2D, .format = f, .extent = {SZ << mip, SZ << mip, 1},
                           .mipLevels = 1 + mip, .arrayLayers = layers, .samples = samples,
                           .usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                    (ds ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
                                        : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)},
      0, &r.i));
  VkMemoryRequirements mr;
  vkGetImageMemoryRequirements(dev, r.i, &mr);
  CK(vkAllocateMemory(dev,
                      &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size,
                                              mtype(mr.memoryTypeBits, 0)},
                      0, &r.m));
  CK(vkBindImageMemory(dev, r.i, r.m, 0));
  CK(vkCreateImageView(
      dev,
      &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = r.i,
                               .viewType = m->kind == 2 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D,
                               .format = f,
                               .subresourceRange = {asp(f), mip, 1, m->kind == 1, m->kind == 2 ? 2 : 1}},
      0, &r.v));
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, 0, 0, 0, 1,
                       &(VkImageMemoryBarrier){VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0,
                                               VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
                                               VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, -1u, -1u, r.i,
                                               {asp(f), 0, 1 + mip, 0, layers}});
  return r;
}
static void msfree(Mi* m) {
  if (!m->i) return;
  vkDestroyImageView(dev, m->v, 0);
  vkDestroyImage(dev, m->i, 0);
  vkFreeMemory(dev, m->m, 0);
}
static VkPipeline mspipe(const Ms* m, int samples, VkRenderPass rp, int sub) {
  static VkPipelineCache pc;
  if (!pc) pc = pcache(0, 0);
  Pso* p = pso(color_vert, sizeof color_vert, color_frag, sizeof color_frag);
  const VkImageAspectFlags a = m->f[1] ? asp(m->f[1]) : 0;
  const VkStencilOpState so = {VK_STENCIL_OP_KEEP, VK_STENCIL_OP_INCREMENT_AND_CLAMP, VK_STENCIL_OP_INVERT,
                               VK_COMPARE_OP_NOT_EQUAL, 255, 255, 2};
  VkPipelineDepthStencilStateCreateInfo di = {
      VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = !!(a & VK_IMAGE_ASPECT_DEPTH_BIT),
      .depthWriteEnable = 1, .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
      .stencilTestEnable = !!(a & VK_IMAGE_ASPECT_STENCIL_BIT), .front = so, .back = so};
  VkPipeline r;
  if (m->f[0] == VK_FORMAT_R32_UINT) p->ss[1].module = mod(msint_frag, sizeof msint_frag);
  p->f[0] = m->f[0];
  p->ms.rasterizationSamples = samples;
  p->gp.pDepthStencilState = &di;
  if (a & VK_IMAGE_ASPECT_DEPTH_BIT) p->ri.depthAttachmentFormat = m->f[1];
  if (a & VK_IMAGE_ASPECT_STENCIL_BIT) p->ri.stencilAttachmentFormat = m->f[1];
  p->ri.viewMask = m->kind == 2 ? 3 : 0;
  if (rp) p->gp.pNext = 0, p->gp.renderPass = rp, p->gp.subpass = sub;
  CK(vkCreateGraphicsPipelines(dev, pc, 1, &p->gp, 0, &r));
  free(p);
  return r;
}
static VkRect2D msarea(const Ms* m) {
  return m->part ? (VkRect2D){{5, 7}, {40, 33}} : (VkRect2D){{0, 0}, {SZ, SZ}};
}
static const VkClearValue mscl[2] = {{.color = {.uint32 = {0x3e800000, 0x3f000000, 0x3f400000, 0x3f800000}}},
                                     {.depthStencil = {0.9f, 1}}};
// the triangles of the step: the first one covers whole pixels
static void msdraw(VkPipeline p, int step, int from, int to) {
  vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
  vkCmdBindVertexBuffers(cb, 0, 1, &msvb.b, &(VkDeviceSize){0});
  vkCmdDraw(cb, 3 * (to - from), 1, 3 * (step * MT + from), 0);
}
static void msbegin(const Ms* m, const Mi* im, const Mi* to, int samples, int load, VkRenderingFlags fl) {
  const VkImageAspectFlags a = m->f[1] ? asp(m->f[1]) : 0;
  const int single = samples > 1 && !to;
  VkMultisampledRenderToSingleSampledInfoEXT si = {
      VK_STRUCTURE_TYPE_MULTISAMPLED_RENDER_TO_SINGLE_SAMPLED_INFO_EXT, 0, 1, samples};
  VkRenderingAttachmentInfo at[2];
  for (int i = 0; i < 2; i++) {
    at[i] = (VkRenderingAttachmentInfo){
        VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = im[i].v, .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
        .loadOp = load ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = i && m->drop && samples > 1 ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = mscl[i]};
    if (samples > 1)
      at[i].resolveMode = i || m->f[0] == VK_FORMAT_R32_UINT ? VK_RESOLVE_MODE_SAMPLE_ZERO_BIT
                                                             : VK_RESOLVE_MODE_AVERAGE_BIT;
    at[i].resolveImageLayout = VK_IMAGE_LAYOUT_GENERAL;
    if (to) at[i].resolveImageView = to[i].v;
  }
  vkCmdBeginRendering(
      cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, single ? &si : 0, fl, msarea(m), 1,
                             m->kind == 2 ? 3 : 0, 1, at, a & VK_IMAGE_ASPECT_DEPTH_BIT ? &at[1] : 0,
                             a & VK_IMAGE_ASPECT_STENCIL_BIT ? &at[1] : 0});
}
// One render pass with the steps as subpasses. one[i]: step i has one sample.
static VkRenderPass mspass(const Ms* m, const int* one, int n) {
  VkAttachmentDescription2 ad[2];
  VkAttachmentReference2 ar[2];
  VkSubpassDescription2 sd[MSTEP];
  VkSubpassDependency2 de[MSTEP * 2];
  const uint32_t vm = m->kind == 2 ? 3 : 0;
  VkSubpassDescriptionDepthStencilResolve dr = {VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_DEPTH_STENCIL_RESOLVE, 0,
                                                VK_RESOLVE_MODE_SAMPLE_ZERO_BIT, VK_RESOLVE_MODE_SAMPLE_ZERO_BIT};
  VkMultisampledRenderToSingleSampledInfoEXT si = {
      VK_STRUCTURE_TYPE_MULTISAMPLED_RENDER_TO_SINGLE_SAMPLED_INFO_EXT, &dr, 1, m->samples};
  VkRenderPass r;
  int nd = 0;
  for (int i = 0; i < 2; i++) {
    const VkAttachmentStoreOp st = i && m->drop ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE;
    const VkAttachmentLoadOp lo = n < MSTEP && m->load ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
    ad[i] = (VkAttachmentDescription2){VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2, 0, 0, m->f[i], 1, lo, st, lo, st,
                                       VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL};
    ar[i] = (VkAttachmentReference2){VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2, 0, i, VK_IMAGE_LAYOUT_GENERAL,
                                     asp(m->f[i])};
  }
  for (int i = 0; i < n; i++) {
    sd[i] = (VkSubpassDescription2){VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2, one[i] ? 0 : &si,
                                    .viewMask = vm, .colorAttachmentCount = 1, .pColorAttachments = &ar[0],
                                    .pDepthStencilAttachment = m->f[1] ? &ar[1] : 0};
    const VkPipelineStageFlags s = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                   VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                   VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    const VkAccessFlags ac = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                             VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    de[nd++] = (VkSubpassDependency2){VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2, 0, i ? i - 1 : VK_SUBPASS_EXTERNAL, i, s, s,
                                      ac, ac, i ? VK_DEPENDENCY_BY_REGION_BIT | (vm ? VK_DEPENDENCY_VIEW_LOCAL_BIT : 0) : 0};
  }
  CK(vkCreateRenderPass2(dev,
                         &(VkRenderPassCreateInfo2){VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2, 0, 0,
                                                    m->f[1] ? 2 : 1, ad, n, sd, nd, de, vm ? 1 : 0, &vm},
                         0, &r));
  return r;
}
enum { MSB = SZ * SZ * 16 * 2 };
static uint8_t msout[2][MSB * 3];
static void msread(const Ms* m, const Mi* im, Buf* b) {
  const int mip = m->kind == 1, layers = m->kind == 2 ? 2 : 1;
  const VkImageAspectFlags a[3] = {VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_ASPECT_STENCIL_BIT};
  barrier();
  for (int i = 0; i < 3; i++)
    if (m->f[!!i] && asp(m->f[!!i]) & a[i])
      vkCmdCopyImageToBuffer(cb, im[!!i].i, VK_IMAGE_LAYOUT_GENERAL, b->b, 1,
                             &(VkBufferImageCopy){.bufferOffset = i * MSB, .imageSubresource = {a[i], mip, mip, layers},
                                                  .imageExtent = {SZ, SZ, 1}});
}
enum { W_REF, W_DYN, W_PASS, W_CHAIN, W_SUBPASSES, W_SUBPASSES1, W_CHAIN1, W_SUSPEND };
static void msrun(const Ms* m, int how, uint8_t* out) {
  static Buf b;
  static VkCommandBuffer cb2;
  static VkCommandPool cp2;
  const int N = m->samples;
  Mi im[2], mu[2] = {{0}};
  VkPipeline p1, pn, extra[MSTEP] = {0};
  VkRenderPass rp = 0;
  VkFramebuffer fb = 0;
  if (!b.b) b = buf(MSB * 3);
  memset(b.p, 0, b.sz);
  p1 = mspipe(m, 1, 0, 0);
  pn = mspipe(m, N, 0, 0);
  begin();
  for (int i = 0; i < 2; i++) im[i] = msimg(m, i, 1);
  VkImageView vs[2] = {im[0].v, im[1].v};
  if (how == W_REF) {
    for (int i = 0; i < 2; i++) mu[i] = msimg(m, i, N);
    msbegin(&(Ms){.f = {m->f[0], m->f[1]}, .kind = m->kind}, im, 0, 1, 0, 0);  // what isn't in the area
    msdraw(p1, 0, 0, MT);
    vkCmdEndRendering(cb);
    barrier();
    Ms all = *m;
    all.part = all.drop = 0;
    msbegin(&all, mu, im, N, 0, 0);
    msdraw(pn, 0, 0, MT);
    vkCmdEndRendering(cb);
    barrier();
    msbegin(m, mu, im, N, m->load, 0);
    msdraw(pn, 1, 0, MT);
    vkCmdEndRendering(cb);
  } else if (how == W_SUBPASSES || how == W_SUBPASSES1) {
    const int one[3] = {1, 0, how == W_SUBPASSES1};
    rp = mspass(m, one, 3);
    CK(vkCreateFramebuffer(dev,
                           &(VkFramebufferCreateInfo){VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, 0, 0, rp,
                                                      m->f[1] ? 2 : 1, vs, SZ, SZ, 1},
                           0, &fb));
    vkCmdBeginRenderPass(cb,
                         &(VkRenderPassBeginInfo){VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, 0, rp, fb, msarea(m), 2,
                                                  mscl},
                         VK_SUBPASS_CONTENTS_INLINE);
    for (int i = 0; i < 3; i++) {
      if (i) vkCmdNextSubpass(cb, VK_SUBPASS_CONTENTS_INLINE);
      extra[i] = mspipe(m, one[i] ? 1 : N, rp, i);
      msdraw(extra[i], i, 0, MT);
    }
    vkCmdEndRenderPass(cb);
  } else {
    Ms all = *m;
    if (how != W_CHAIN && how != W_CHAIN1) all.part = 0;
    msbegin(&all, im, 0, 1, 0, 0);
    msdraw(p1, 0, 0, MT);
    vkCmdEndRendering(cb);
    barrier();
    if (how == W_PASS) {
      rp = mspass(m, (int[]){0}, 1);
      CK(vkCreateFramebuffer(dev,
                             &(VkFramebufferCreateInfo){VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, 0, 0, rp,
                                                        m->f[1] ? 2 : 1, vs, SZ, SZ, 1},
                             0, &fb));
      vkCmdBeginRenderPass(cb,
                           &(VkRenderPassBeginInfo){VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, 0, rp, fb, msarea(m), 2,
                                                    mscl},
                           VK_SUBPASS_CONTENTS_INLINE);
      extra[0] = mspipe(m, N, rp, 0);
      msdraw(extra[0], 1, 0, MT);
      vkCmdEndRenderPass(cb);
    } else if (how == W_SUSPEND) {
      if (!cb2) {
        CK(vkCreateCommandPool(dev, &(VkCommandPoolCreateInfo){VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT}, 0, &cp2));
        CK(vkAllocateCommandBuffers(
            dev, &(VkCommandBufferAllocateInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, cp2, 0, 1}, &cb2));
      }
      msbegin(m, im, 0, N, m->load, VK_RENDERING_SUSPENDING_BIT);
      msdraw(pn, 1, 0, MT / 2);
      vkCmdEndRendering(cb);
      CK(vkEndCommandBuffer(cb));
      VkCommandBuffer first = cb;
      cb = cb2;
      begin();
      msbegin(m, im, 0, N, m->load, VK_RENDERING_RESUMING_BIT);
      msdraw(pn, 1, MT / 2, MT);
      vkCmdEndRendering(cb);
      msread(m, im, &b);
      barrier();
      CK(vkEndCommandBuffer(cb));
      cb = first;
      CK(vkQueueSubmit(q, 1,
                       &(VkSubmitInfo){VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 2,
                                       .pCommandBuffers = (VkCommandBuffer[]){cb, cb2}},
                       fe));
      CK(vkWaitForFences(dev, 1, &fe, 1, 20000000000ull));
      CK(vkResetFences(dev, 1, &fe));
      goto done;
    } else {
      Ms keep = *m;
      if (how != W_DYN) keep.drop = 0;
      msbegin(&keep, im, 0, N, how == W_DYN ? m->load : 1, 0);
      msdraw(pn, 1, 0, MT);
      vkCmdEndRendering(cb);
      if (how != W_DYN) {
        const int n = how == W_CHAIN1 ? 1 : N;
        barrier();
        msbegin(m, im, 0, n, 1, 0);
        msdraw(n > 1 ? pn : p1, 2, 0, MT);
        vkCmdEndRendering(cb);
      }
    }
  }
  msread(m, im, &b);
  end();
done:
  memcpy(out, b.p, MSB * 3);
  if (m->f[1] == VK_FORMAT_D24_UNORM_S8_UINT)  // the other bits can be anything
    for (int i = 0; i < SZ * SZ * 2; i++) out[MSB + 4 * i + 3] = 0;
  if (m->drop) memset(out + MSB, 0, 2 * MSB);
  for (int i = 0; i < 2; i++) msfree(&im[i]), msfree(&mu[i]);
  for (int i = 0; i < MSTEP; i++) vkDestroyPipeline(dev, extra[i], 0);
  vkDestroyPipeline(dev, p1, 0);
  vkDestroyPipeline(dev, pn, 0);
  vkDestroyFramebuffer(dev, fb, 0);
  vkDestroyRenderPass(dev, rp, 0);
}
static void t_ms(void) {
  static const struct {
    VkFormat f;
    const char* n;
  } cf[] = {{VK_FORMAT_R8G8B8A8_UNORM, "RGBA8"}, {VK_FORMAT_R16G16B16A16_SFLOAT, "RGBA16F"},
            {VK_FORMAT_R32G32B32A32_SFLOAT, "RGBA32F"}, {VK_FORMAT_R32_UINT, "R32UI"}},
    df[] = {{0, "no depth"}, {VK_FORMAT_D16_UNORM, "D16"}, {VK_FORMAT_D32_SFLOAT, "D32F"},
            {VK_FORMAT_D24_UNORM_S8_UINT, "D24S8"}, {VK_FORMAT_D32_SFLOAT_S8_UINT, "D32FS8"}, {VK_FORMAT_S8_UINT, "S8"}};
  static const struct {
    int a, b;
    const char* n;
  } cmp[] = {{W_REF, W_DYN, "dynamic rendering"}, {W_REF, W_PASS, "render pass"},
             {W_CHAIN, W_SUBPASSES, "subpasses"}, {W_CHAIN1, W_SUBPASSES1, "subpasses, the last with one sample"},
             {W_DYN, W_SUSPEND, "suspended"}};
  if (!fms.multisampledRenderToSingleSampled) {
    skip("msrtss", "no VK_EXT_multisampled_render_to_single_sampled");
    return;
  }
  msvb = buf(MSTEP * MT * 3 * sizeof(Vtx));
  Vtx* v = msvb.p;
  for (int s = 0; s < MSTEP; s++)
    for (int i = 0; i < MT * 3; i++, v++) {
      *v = (Vtx){{(rnd_() % 2000) / 1000.f - 1, (rnd_() % 2000) / 1000.f - 1},
                 {rnd_(), rnd_(), rnd_(), 255}, {0, 0}, (rnd_() % 1000) / 1000.f};
      if (!s && i % 6 == 5) {
        const int x = rnd_() % 56, y = rnd_() % 56;
        const float z = (rnd_() % 1000) / 1000.f;
        quad(v - 5, x, y, x + 1 + rnd_() % (SZ - x), y + 1 + rnd_() % (SZ - y), rnd_() | 0xff000000);
        for (int k = 0; k < 6; k++) v[-k].z = z;
      }
    }
  for (unsigned c = 0; c < sizeof cf / sizeof *cf; c++) {
    if (getenv("MSFORMAT") && atoi(getenv("MSFORMAT")) != c) continue;
    VkSubpassResolvePerformanceQueryEXT pq = {VK_STRUCTURE_TYPE_SUBPASS_RESOLVE_PERFORMANCE_QUERY_EXT};
    VkFormatProperties2 fp = {VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2, &pq};
    vkGetPhysicalDeviceFormatProperties2(pd, cf[c].f, &fp);
    for (unsigned t = 0; t < sizeof cmp / sizeof *cmp; t++) {
      int bad = 0, lit = 0, runs = 0, badruns = 0;
      char first[120] = "", s[300];
      for (unsigned d = 0; d < sizeof df / sizeof *df; d++)
        for (int i = 0; i < 16; i++) {
          Ms m = {{cf[c].f, df[d].f}, i & 1 ? 4 : 2, i >> 1 & 1, i >> 2 & 1, (i + d) % 3, i >> 3 & 1 && df[d].f};
          VkImageFormatProperties ip[2] = {{.sampleCounts = -1}, {.sampleCounts = -1}};
          int ok = 1;
          for (int k = 0; k < 2; k++)
            if (m.f[k])
              ok &= !vkGetPhysicalDeviceImageFormatProperties(
                  pd, m.f[k], VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL,
                  VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                      (k ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT),
                  MSFLAG, &ip[k]);
          if (!ok || !(ip[0].sampleCounts & ip[1].sampleCounts & m.samples)) continue;
          for (int k = 0; k < 2; k++) msrun(&m, k ? cmp[t].b : cmp[t].a, msout[k]);
          int bi = 0, at = -1;
          for (int k = 0; k < MSB * 3; k += 4) {
            uint32_t a, b;
            memcpy(&a, msout[0] + k, 4);
            memcpy(&b, msout[1] + k, 4);
            if (a != b && !bi++) at = k;
            lit += k < MSB && a && a != *(uint32_t*)msout[0];
          }
          runs++;
          bad += bi;
          badruns += !!bi;
          if (bi && getenv("VERBOSE"))
            printf("     %s %s x%d load %d part %d view %d drop %d: plane %d word %d, %d values, %08x %08x\n", cmp[t].n,
                   df[d].n, m.samples, m.load, m.part, m.kind, m.drop, at / MSB, at % MSB / 4, bi,
                   *(uint32_t*)&msout[0][at], *(uint32_t*)&msout[1][at]);
          if (bi && !*first)
            snprintf(first, sizeof first, "; first: %s x%d load %d part %d view %d drop %d, plane %d word %d, %d values",
                     df[d].n, m.samples, m.load, m.part, m.kind, m.drop, at / MSB, at % MSB / 4, bi);
        }
      snprintf(s, sizeof s, "%s%s, %s: %d of %d renders differ, %d values%s", cf[c].n, pq.optimal ? " (in the tile)" : "",
               cmp[t].n, badruns, runs, bad, first);
      res("msrtss", !runs || (!nogpu && (bad || !lit)), s);
    }
  }
  buf_free(&msvb);
}

// ---- the depth of each level of an image: only the memory of the level can change
static void t_lvl(void) {
  const VkFormat fs[] = {VK_FORMAT_D16_UNORM, VK_FORMAT_D32_SFLOAT, VK_FORMAT_D24_UNORM_S8_UINT,
                         VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_S8_UINT};
  const int bpp[] = {2, 4, 4, 8, 1};
  if (!strstr(device, "PowerVR")) {
    skip("levels", "it knows only the layout of the memory of PowerVR");
    return;
  }
  for (int fi = 0; fi < 5; fi++) {
    int bad = 0, runs = 0;
    char d[200], first[100] = "";
    const VkImageUsageFlags us = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    VkImageFormatProperties ip;
    if (vkGetPhysicalDeviceImageFormatProperties(pd, fs[fi], VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL, us, 0, &ip))
      continue;
    for (int k = 0; k < 5 * 2 * 3; k++) {
      const int size = 256 >> k / 6, lay = k / 3 % 2, lv = k % 3, s = size >> lv;
      const VkImageAspectFlags as = asp(fs[fi]);
      VkImage im;
      VkDeviceMemory m;
      VkImageView v;
      VkMemoryRequirements mr;
      uint8_t* p;
      CK(vkCreateImage(dev,
                       &(VkImageCreateInfo){VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
                                            .format = fs[fi], .extent = {size, size, 1}, .mipLevels = 3,
                                            .arrayLayers = 4, .samples = 1, .usage = us},
                       0, &im));
      vkGetImageMemoryRequirements(dev, im, &mr);
      const int type = mtype(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
      if (type < 0) {
        skip("levels", "the images can't be seen by the CPU");
        return;
      }
      CK(vkAllocateMemory(dev, &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size, type}, 0,
                          &m));
      CK(vkBindImageMemory(dev, im, m, 0));
      CK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, (void**)&p));
      memset(p, 0xa5, mr.size);
      CK(vkCreateImageView(dev,
                           &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = im,
                                                    .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = fs[fi],
                                                    .subresourceRange = {as, lv, 1, lay, 1}},
                           0, &v));
      begin();
      VkRenderingAttachmentInfo at = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = v,
                                      .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                      .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                                      .clearValue = {.depthStencil = {0.3f, 7}}};
      vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, 0, 0, 0,
                           1,
                           &(VkImageMemoryBarrier){VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0,
                                                   VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
                                                   VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, -1u, -1u, im,
                                                   {as, 0, 3, 0, 4}});
      vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, 0, 0, {{0, 0}, {s, s}}, 1, 0, 0, 0,
                                                 as & VK_IMAGE_ASPECT_DEPTH_BIT ? &at : 0,
                                                 as & VK_IMAGE_ASPECT_STENCIL_BIT ? &at : 0});
      vkCmdEndRendering(cb);
      end();
      int a = -1, b = 0;
      for (int i = 0; i < mr.size / bpp[fi]; i++) {
        int c = 0;
        for (int j = 0; j < bpp[fi]; j++) c |= p[i * bpp[fi] + j] != 0xa5;
        if (c && a < 0) a = i;
        if (c) b = i;
      }
      runs++;
      if ((a < 0 || b + 1 - a != s * s) && !bad++)
        snprintf(first, sizeof first, "; first: size %d, layer %d, level %d, changed %d..%d", size, lay, lv, a, b);
      vkDestroyImageView(dev, v, 0);
      vkDestroyImage(dev, im, 0);
      vkFreeMemory(dev, m, 0);
    }
    snprintf(d, sizeof d, "depth format %d: %d of %d levels wrong%s", fs[fi], bad, runs, first);
    res("levels", !nogpu && bad, d);
  }
}

// ---- attributes of the vertices: the fetch in groups against the one with robust access
static VkPhysicalDevicePipelineRobustnessFeaturesEXT fpr = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_ROBUSTNESS_FEATURES_EXT};
static void t_attr(void) {
  static const struct {
    VkFormat f;
    int size;
  } fs[] = {{VK_FORMAT_R32G32B32A32_SFLOAT, 16}, {VK_FORMAT_R32G32B32_SFLOAT, 12}, {VK_FORMAT_R32G32_SFLOAT, 8},
            {VK_FORMAT_R32_SFLOAT, 4},           {VK_FORMAT_R8G8B8A8_UNORM, 4},    {VK_FORMAT_R16G16_SNORM, 4},
            {VK_FORMAT_R16G16B16A16_UNORM, 8},   {VK_FORMAT_R8G8_UNORM, 2},        {VK_FORMAT_R16_SFLOAT, 2},
            {VK_FORMAT_A2B10G10R10_UNORM_PACK32, 4}, {VK_FORMAT_R16G16B16_SFLOAT, 6}};
  enum { NV = SZ * SZ, MAXS = 512 };
  if (!fpr.pipelineRobustness) {
    skip("attributes", "no VK_EXT_pipeline_robustness");
    return;
  }
  Buf vb = buf(NV * MAXS * 2);
  const VkFormat att_fmt = VK_FORMAT_R8G8B8A8_UNORM;
  const Img att_im = rt;
  char d[200], first[100] = "";
  for (uint32_t i = 0; i < vb.sz / 2; i++) ((uint16_t*)vb.p)[i] = rnd_() % 0x7000;  // no infinities
  static uint32_t out[2][SZ * SZ];
  int bad = 0, runs = 0, lit = 0;
  for (int r = 0; r < 64; r++) {
    VkVertexInputAttributeDescription va[8];
    int off[2] = {0, 0}, order[8];
    // half of them in the order of the locations, and the others mixed, with holes
    for (int i = 0; i < 8; i++) order[i] = i;
    if (r & 1)
      for (int i = 7; i > 0; i--) {
        int j = rnd_() % (i + 1), t = order[i];
        order[i] = order[j], order[j] = t;
      }
    for (int i = 0; i < 8; i++) {
      const int f = rnd_() % (r & 2 ? 11 : 4), b = r & 4 ? rnd_() % 2 : 0;
      off[b] = (off[b] + 3) & ~3;
      if (r & 8 && !(rnd_() % 3)) off[b] += 4;
      va[order[i]] = (VkVertexInputAttributeDescription){order[i], b, fs[f].f, off[b]};
      off[b] += fs[f].size;
    }
    for (int k = 0; k < 2; k++) {
      VkPipelineRobustnessCreateInfoEXT ri = {
          VK_STRUCTURE_TYPE_PIPELINE_ROBUSTNESS_CREATE_INFO_EXT, 0,
          VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DISABLED_EXT, VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DISABLED_EXT,
          k ? VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DISABLED_EXT
            : VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_ROBUST_BUFFER_ACCESS_EXT};
      Pso* p = pso(attr_vert, sizeof attr_vert, color_frag, sizeof color_frag);
      VkPipeline g;
      p->ri.pNext = &ri;
      p->ia.topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
      p->vi.vertexAttributeDescriptionCount = 8;
      p->vi.vertexBindingDescriptionCount = 2;
      p->vi.pVertexAttributeDescriptions = va;
      for (int i = 0; i < 2; i++)
        p->vb[i] = (VkVertexInputBindingDescription){i, (off[i] + 3) & ~3,
                                                     r & 16 && i ? VK_VERTEX_INPUT_RATE_INSTANCE
                                                                 : VK_VERTEX_INPUT_RATE_VERTEX};
      if (!p->vb[1].stride) p->vb[1].stride = 4;
      p->f[0] = att_fmt;
      g = pipe_(p);
      begin();
      general(att_im.i);
      rbegin(0, att_im.v, 0);
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g);
      vkCmdBindVertexBuffers(cb, 0, 2, (VkBuffer[]){vb.b, vb.b}, (VkDeviceSize[]){0, NV * MAXS});
      vkCmdDraw(cb, NV, 1, 0, r % 3);
      vkCmdEndRendering(cb);
      readback(att_im.i);
      end();
      memcpy(out[k], back.p, sizeof out[k]);
      vkDestroyPipeline(dev, g, 0);
      free(p);
    }
    int n = 0;
    for (int i = 0; i < SZ * SZ; i++) n += out[0][i] != out[1][i], lit += out[0][i] != out[0][0];
    runs++;
    if (n && !bad++) snprintf(first, sizeof first, "; first: layout %d, %d vertices", r, n);
  }
  snprintf(d, sizeof d, "%d of %d layouts differ%s", bad, runs, first);
  res("attributes", !nogpu && (bad || !lit), d);
  // how long the vertices take: triangles that aren't visible
  double ms[2] = {0};
  for (int k = 0; k < 2; k++) {
    VkPipelineRobustnessCreateInfoEXT ri = {
        VK_STRUCTURE_TYPE_PIPELINE_ROBUSTNESS_CREATE_INFO_EXT, 0, VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DISABLED_EXT,
        VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DISABLED_EXT, VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_DISABLED_EXT};
    Pso* p = pso(attr_vert, sizeof attr_vert, color_frag, sizeof color_frag);
    VkVertexInputAttributeDescription va[8];
    p->ri.pNext = &ri;
    p->ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    p->rs.cullMode = VK_CULL_MODE_FRONT_AND_BACK;
    p->vi.vertexAttributeDescriptionCount = 8;
    p->vi.pVertexAttributeDescriptions = va;
    // the same data, but the first one isn't in the order of the registers
    for (int i = 0; i < 8; i++)
      va[i] = (VkVertexInputAttributeDescription){i, 0, VK_FORMAT_R32G32_SFLOAT, k ? i * 8 : (i * 5 % 8) * 8};
    p->vb[0] = (VkVertexInputBindingDescription){0, 64, VK_VERTEX_INPUT_RATE_VERTEX};
    p->f[0] = att_fmt;
    VkPipeline g = pipe_(p);
    for (int r = 0; r < 4; r++) {
      begin();
      general(att_im.i);
      rbegin(0, att_im.v, 0);
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g);
      vkCmdBindVertexBuffers(cb, 0, 1, &vb.b, &(VkDeviceSize){0});
      for (int i = 0; i < 64; i++) vkCmdDraw(cb, 32766, 1, i, 0);
      vkCmdEndRendering(cb);
      double t0 = now();
      end();
      double t = now() - t0;
      if (!r || t < ms[k]) ms[k] = t;
    }
    vkDestroyPipeline(dev, g, 0);
    free(p);
  }
  snprintf(d, sizeof d, "2 million vertices with 8 attributes: mixed %.2f ms, in order %.2f ms", ms[0], ms[1]);
  res("attributes", 0, d);
  buf_free(&vb);
}

// ---- small triangles, whose pixels the hardware can shade together. The images have to be the same
// with another driver: MERGEFILE=file writes them, or compares them if the file exists.
static void t_merge(void) {
  static const char* const names[] = {"colour",  "derivatives", "atomics", "discard",
                                      "blending", "coordinates", "long shader"};
  enum { G = 96, NV = G * G * 6 };
  const char* fn = getenv("MERGEFILE");
  FILE* f = fn ? fopen(fn, "rb") : 0;
  FILE* w = fn && !f ? fopen(fn, "wb") : 0;
  static uint32_t old[SZ * SZ];
  Buf vb = buf(NV * sizeof(Vtx));
  Vtx* v = vb.p;
  Img ms = image(VK_FORMAT_R8G8B8A8_UNORM, 4, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, 0);
  Buf cn = buf(256);
  VkDescriptorPool po;
  VkDescriptorSet se;
  CK(vkCreateDescriptorPool(dev,
                            &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, 0, 1, 1,
                                                          &(VkDescriptorPoolSize){VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}},
                            0, &po));
  CK(vkAllocateDescriptorSets(
      dev, &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, po, 1, &sl0}, &se));
  vkUpdateDescriptorSets(dev, 1,
                         &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, se, 0, 0, 1,
                                                 VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 0,
                                                 &(VkDescriptorBufferInfo){cn.b, 0, 256}},
                         0, 0);
  srand(1);
  static float g[G + 1][G + 1][2];
  for (int y = 0; y <= G; y++)
    for (int x = 0; x <= G; x++)
      g[y][x][0] = (x + 0.6f * (rand() % 1000) / 1000) * 2 / G - 1, g[y][x][1] = (y + 0.6f * (rand() % 1000) / 1000) * 2 / G - 1;
  for (int i = 0; i < NV; i++) {
    static const uint8_t k[6][2] = {{0, 0}, {1, 0}, {0, 1}, {0, 1}, {1, 0}, {1, 1}};
    const int x = i / 6 % G + k[i % 6][0], y = i / 6 / G + k[i % 6][1];
    const uint32_t h = (x * 73856093u) ^ (y * 19349663u);
    v[i] = (Vtx){{g[y][x][0], g[y][x][1]}, {h, h >> 8, h >> 16, h >> 24}, {0, 0}, 0.5f};
  }
  for (int n = 1; n <= 4; n += 3)
    for (int m = 0; m < 7; m++) {
      double best = 1e9;
      char d[200];
      Pso* p = pso(color_vert, sizeof color_vert, merge_frag, sizeof merge_frag);
      p->ss[1].pSpecializationInfo =
          &(VkSpecializationInfo){1, &(VkSpecializationMapEntry){0, 0, 4}, 4, &(int){m}};
      p->ms.rasterizationSamples = n;
      if (m == 4) p->ba[0] = (VkPipelineColorBlendAttachmentState){1, VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, 0, 1, 0, 0, 15};
      VkPipeline g_ = pipe_(p);
      uint32_t* const count = cn.p;
      uint32_t was[2] = {0};
      for (int r = 0; r < 5; r++) {
        count[0] = count[1] = 0;
        begin();
        general(rt.i);
        if (n > 1) general(ms.i);
        VkRenderingAttachmentInfo ca = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                                        .imageView = n > 1 ? ms.v : rt.v, .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
                                        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
        if (n > 1) ca.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT, ca.resolveImageView = rt.v, ca.resolveImageLayout = VK_IMAGE_LAYOUT_GENERAL;
        vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, 0, 0, {{0, 0}, {SZ, SZ}}, 1, 0, 1, &ca});
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g_);
        vkCmdBindVertexBuffers(cb, 0, 1, &vb.b, &(VkDeviceSize){0});
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pl0, 0, 1, &se, 0, 0);
        for (int i = 0; i < (m == 4 ? 16 : 4); i++) vkCmdDraw(cb, NV, 1, 0, 0);
        vkCmdEndRendering(cb);
        readback(rt.i);
        double t0 = now();
        end();
        if (now() - t0 < best) best = now() - t0;
      }
      int bad = 0, lit = 0;
      if (w) fwrite(count, 4, 2, w), fwrite(back.p, 4, SZ * SZ, w);
      if (f && fread(was, 4, 2, f) == 2 && (was[0] != count[0] || was[1] != count[1])) bad++;
      if (f && fread(old, 4, SZ * SZ, f) == SZ * SZ)
        for (int i = 0; i < SZ * SZ; i++) bad += old[i] != px(i % SZ, i / SZ);
      for (int i = 0; i < SZ * SZ; i++) lit += px(i % SZ, i / SZ) != px(0, 0);
      snprintf(d, sizeof d, "%s, %d samples: %.2f ms, the shader ran %u times%s, %d differences from the file", names[m], n, best,
               count[0], f ? "" : ", no file", bad);
      res("merge", !nogpu && (bad || (!lit && m != 5)), d);
      vkDestroyPipeline(dev, g_, 0);
      free(p);
    }
  if (f) fclose(f);
  if (w) fclose(w);
  buf_free(&vb);
}

// ---- attachments that a draw doesn't change, because of the write mask, keep what they had
static void t_masked(void) {
  if (!v10.features.independentBlend) {
    skip("masked", "no independentBlend");
    return;
  }
  Buf vb = buf(12 * sizeof(Vtx)), pb = buf(2 * SZ * SZ * 4);
  const VkImageUsageFlags us = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
  Img im[2] = {image(VK_FORMAT_R8G8B8A8_UNORM, 1, us, 0), image(VK_FORMAT_R8G8B8A8_UNORM, 1, us, 0)};
  quad(vb.p, 0, 0, SZ, SZ, 0xff00ff00);
  // a draw before it, of the left half, so that the GPU has another shader
  quad((Vtx*)vb.p + 6, 0, 0, SZ / 2, SZ, 0xffff0000);
  Pso* p1 = pso(color_vert, sizeof color_vert, masked_frag, sizeof masked_frag);
  p1->cs.attachmentCount = p1->ri.colorAttachmentCount = 2;
  VkPipeline g1 = pipe_(p1);
  for (int k = 0; k < (fgl.graphicsPipelineLibrary ? 2 : 1); k++)
    for (int m = 0; m < 5; m++) {  // the mask of each attachment, and then a shader without the second output
      const int mask[2] = {m == 4 || m & 1 ? 15 : 0, m < 4 && m & 2 ? 15 : 0};
      Pso* p = m < 4 ? pso(color_vert, sizeof color_vert, masked_frag, sizeof masked_frag)
                     : pso(color_vert, sizeof color_vert, masked1_frag, sizeof masked1_frag);
      p->cs.attachmentCount = p->ri.colorAttachmentCount = 2;
      p->ba[0].colorWriteMask = mask[0], p->ba[1].colorWriteMask = mask[1];
      split = k;
      VkPipeline g = pipe_(p);
      split = 0;
      begin();
      VkRenderingAttachmentInfo ca[2];
      for (int i = 0; i < 2; i++) {
        general(im[i].i);
        ca[i] = (VkRenderingAttachmentInfo){VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = im[i].v,
                                            .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                            .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .clearValue.color = {{1, 0, 0, 1}}};
      }
      vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, 0, 0, {{0, 0}, {SZ, SZ}}, 1, 0, 2, ca});
      vkCmdBindVertexBuffers(cb, 0, 1, &vb.b, &(VkDeviceSize){0});
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g1);
      vkCmdDraw(cb, 6, 1, 6, 0);
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g);
      vkCmdDraw(cb, 6, 1, 0, 0);
      vkCmdEndRendering(cb);
      barrier();
      for (int i = 0; i < 2; i++)
        vkCmdCopyImageToBuffer(cb, im[i].i, VK_IMAGE_LAYOUT_GENERAL, pb.b, 1,
                               &(VkBufferImageCopy){i * SZ * SZ * 4, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                                    .imageExtent = {SZ, SZ, 1}});
      end();
      int bad[2] = {0};
      for (int i = 0; i < 2; i++)
        for (int j = 0; j < SZ * SZ; j++) bad[i] += ((uint32_t*)pb.p)[i * SZ * SZ + j] != (mask[i] ? 0xff00ff00 : j % SZ < SZ / 2 ? 0xffff0000 : 0xff0000ff);
      char d[200];
      snprintf(d, sizeof d, "masks %2d and %2d%s%s: %d and %d wrong pixels, the first of each half are %08x %08x and %08x %08x", mask[0], mask[1],
               m < 4 ? "" : ", the shader has one output", k ? ", linked" : "", bad[0], bad[1], ((uint32_t*)pb.p)[0],
               ((uint32_t*)pb.p)[SZ / 2], ((uint32_t*)pb.p)[SZ * SZ], ((uint32_t*)pb.p)[SZ * SZ + SZ / 2]);
      res("masked", !nogpu && (bad[0] || bad[1]), d);
      free_libs();
      vkDestroyPipeline(dev, g, 0);
      free(p);
    }
  vkDestroyPipeline(dev, g1, 0);
  free(p1);
  buf_free(&vb), buf_free(&pb);
}

// ---- shaders with more values than registers: the others go to memory and come back
static void spill_c(const uint32_t* v, uint32_t id, uint32_t o[4]) {  // the same as in spill.glsl
  uint32_t t[320], y = id;
  for (int n = 0; n < 320; n++) t[n] = (v[(id + n) & 255] ^ n) * (2 * n + 1);
  for (int n = 0; n < 160; n++) y = y * 3 + (t[n] * t[319 - n] ^ t[(n * 7 + 3) % 320]);
  o[0] = t[100] + t[17] * t[250], o[1] = t[203] + t[17] * t[33], o[2] = t[51] + t[300] * t[121], o[3] = y + t[222] * t[10];
}
static void t_spill(void) {
  Buf b = buf(256 * 4 + 256 * 16), vb = buf(6 * sizeof(Vtx));
  uint32_t *v = b.p, *o = v + 256, w[4];
  char d[200];
  for (int i = 0; i < 256; i++) v[i] = rnd_() * 2654435761u;
  VkDescriptorPool po;
  VkDescriptorSet se;
  VkPipeline g;
  CK(vkCreateDescriptorPool(dev,
                            &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, 0, 1, 1,
                                                          &(VkDescriptorPoolSize){VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}},
                            0, &po));
  CK(vkAllocateDescriptorSets(
      dev, &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, po, 1, &sl0}, &se));
  vkUpdateDescriptorSets(dev, 1,
                         &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, se, 0, 0, 1,
                                                 VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 0,
                                                 &(VkDescriptorBufferInfo){b.b, 0, b.sz}},
                         0, 0);
  double t = now(), u;
  CK(vkCreateComputePipelines(dev, 0, 1,
                              &(VkComputePipelineCreateInfo){VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                                                             .stage = STG(COMPUTE, spill_comp), .layout = pl0},
                              0, &g));
  t = now() - t;
  begin();
  vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, g);
  vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl0, 0, 1, &se, 0, 0);
  vkCmdDispatch(cb, 8, 1, 1);
  u = now();
  end();
  u = now() - u;
  int bad[4] = {0};
  for (int id = 0; id < 256; id++) {
    spill_c(v, id, w);
    for (int c = 0; c < 4; c++) bad[c] += o[id * 4 + c] != w[c];
  }
  snprintf(d, sizeof d, "compute: %d %d %d %d of 256 values are wrong in each component, compiled in %.0f ms, %.2f ms in the GPU", bad[0],
           bad[1], bad[2], bad[3], t, u);
  res("spill", !nogpu && (bad[0] || bad[1] || bad[2] || bad[3]), d);
  vkDestroyPipeline(dev, g, 0);

  quad(vb.p, 0, 0, SZ, SZ, 0);
  Img rt = image(VK_FORMAT_R32_UINT, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, 0);
  // the samples of a pixel share the registers; the last one runs the shader for each of the samples
  static const int smp[] = {1, 2, 4, 4};
  for (int m = 0; m < 4; m++) {
    const int all = m == 3;
    if (all && !v10.features.sampleRateShading) break;
    Img ms = {0};
    if (m) ms = image(VK_FORMAT_R32_UINT, smp[m], VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, 0);
    Pso* p = pso(color_vert, sizeof color_vert, spill_frag, sizeof spill_frag);
    p->f[0] = VK_FORMAT_R32_UINT;
    p->ms.rasterizationSamples = smp[m];
    p->ms.sampleShadingEnable = all, p->ms.minSampleShading = 1;
    t = now();
    g = pipe_(p);
    t = now() - t;
    begin();
    general(rt.i);
    if (m) general(ms.i);
    VkRenderingAttachmentInfo ca = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = m ? ms.v : rt.v,
                                    .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                    .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
    if (m) ca.resolveMode = VK_RESOLVE_MODE_SAMPLE_ZERO_BIT, ca.resolveImageView = rt.v, ca.resolveImageLayout = VK_IMAGE_LAYOUT_GENERAL;
    vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, 0, 0, {{0, 0}, {SZ, SZ}}, 1, 0, 1, &ca});
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g);
    vkCmdBindVertexBuffers(cb, 0, 1, &vb.b, &(VkDeviceSize){0});
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pl0, 0, 1, &se, 0, 0);
    vkCmdDraw(cb, 6, 1, 0, 0);
    vkCmdEndRendering(cb);
    readback(rt.i);
    u = now();
    end();
    u = now() - u;
    int wrong = 0;
    for (int i = 0; i < SZ * SZ; i++) {
      spill_c(v, i % SZ + i / SZ * 64, w);
      wrong += px(i % SZ, i / SZ) != (w[0] ^ w[1] * 3 ^ w[2] * 5 ^ w[3] * 7);
    }
    snprintf(d, sizeof d, "fragment, %d samples%s: %d of %d pixels are wrong, compiled in %.0f ms, %.2f ms in the GPU", smp[m],
             all ? ", all shaded" : "", wrong, SZ * SZ, t, u);
    res("spill", !nogpu && wrong, d);
    vkDestroyPipeline(dev, g, 0);
    free(p);
  }
  buf_free(&b), buf_free(&vb);
}

// ---- how long floats of 16 bits take, against the ones of 32 bits
static void t_half(void) {
  VkPhysicalDeviceVulkan12Features* f = 0;
  for (VkBaseOutStructure* s = v10.pNext; s; s = s->pNext)
    if (s->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES) f = (void*)s;
  if (!f || !f->shaderFloat16) {
    skip("half", "no shaderFloat16");
    return;
  }
  Buf b = buf(1024);
  VkDescriptorPool po;
  VkDescriptorSet se;
  VkPipeline p[2];
  double best[2] = {1e9, 1e9};
  uint8_t out[2][1024];
  char d[200];
  int worst = 0;
  CK(vkCreateDescriptorPool(dev,
                            &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, 0, 1, 1,
                                                          &(VkDescriptorPoolSize){VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}},
                            0, &po));
  CK(vkAllocateDescriptorSets(
      dev, &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, po, 1, &sl0}, &se));
  vkUpdateDescriptorSets(dev, 1,
                         &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, se, 0, 0, 1,
                                                 VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 0,
                                                 &(VkDescriptorBufferInfo){b.b, 0, 1024}},
                         0, 0);
  for (int k = 0; k < 2; k++) {
    VkComputePipelineCreateInfo ci = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                                      .stage = STG(COMPUTE, half_comp), .layout = pl0};
    ci.stage.pSpecializationInfo = &(VkSpecializationInfo){1, &(VkSpecializationMapEntry){0, 0, 4}, 4, &k};
    CK(vkCreateComputePipelines(dev, 0, 1, &ci, 0, &p[k]));
    for (int r = 0; r < 5; r++) {
      begin();
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, p[k]);
      vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl0, 0, 1, &se, 0, 0);
      vkCmdDispatch(cb, 1024, 1, 1);
      double t = now();
      end();
      t = now() - t;
      if (t < best[k]) best[k] = t;
    }
    memcpy(out[k], b.p, 1024);
    vkDestroyPipeline(dev, p[k], 0);
  }
  for (int i = 0; i < 1024; i++)
    if (abs(out[0][i] - out[1][i]) > worst) worst = abs(out[0][i] - out[1][i]);
  snprintf(d, sizeof d, "32 bits %.2f ms, 16 bits %.2f ms, the results differ by up to %d/255", best[0], best[1], worst);
  res("half", !nogpu && worst > 2, d);
  buf_free(&b);
}

// ---- pipelines that are linked from libraries without compiling, against the ones that are compiled
typedef struct {
  const uint32_t* c;
  size_t s;
} Spv;
#define LV(n) {link##n##_vert, sizeof link##n##_vert}
#define LF(n) {link##n##_frag, sizeof link##n##_frag}
static const Spv lvs[] = {LV(0), LV(1), LV(2), LV(3), LV(4), LV(5)};
static const Spv lfs[] = {LF(0), LF(1), LF(2), LF(3), LF(4), LF(5), LF(6), LF(7), LF(8), LF(9), LF(10), LF(11), LF(12), LF(13), LF(14)};
// kind: 0 = floats, 1 = half floats, 2 = any bits
static const struct {
  VkFormat f;
  int size, kind;
} lat[] = {{VK_FORMAT_R32G32B32A32_SFLOAT, 16, 0}, {VK_FORMAT_R32G32B32_SFLOAT, 12, 0},
           {VK_FORMAT_R32G32_SFLOAT, 8, 0},        {VK_FORMAT_R32_SFLOAT, 4, 0},
           {VK_FORMAT_R16G16B16A16_SFLOAT, 8, 1},  {VK_FORMAT_R16G16_SFLOAT, 4, 1},
           {VK_FORMAT_R16_SFLOAT, 2, 1},           {VK_FORMAT_R8G8B8A8_UNORM, 4, 2},
           {VK_FORMAT_B8G8R8A8_UNORM, 4, 2},       {VK_FORMAT_R8G8B8A8_SNORM, 4, 2},
           {VK_FORMAT_R8G8_UNORM, 2, 2},           {VK_FORMAT_R8_UNORM, 1, 2},
           {VK_FORMAT_R16G16B16A16_UNORM, 8, 2},   {VK_FORMAT_R16G16_SNORM, 4, 2},
           {VK_FORMAT_R16_UNORM, 2, 2},            {VK_FORMAT_A2B10G10R10_UNORM_PACK32, 4, 2},
           {VK_FORMAT_A2B10G10R10_SNORM_PACK32, 4, 2}, {VK_FORMAT_R8G8B8A8_USCALED, 4, 2}};
static const VkFormat lcf[] = {VK_FORMAT_R8G8B8A8_UNORM,      VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT,
                               VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_R32_SFLOAT,     VK_FORMAT_A2B10G10R10_UNORM_PACK32,
                               VK_FORMAT_R5G6B5_UNORM_PACK16, VK_FORMAT_R8G8_UNORM};
static const int lcs[] = {4, 4, 8, 16, 4, 4, 2, 2};
#define LFN (sizeof lcf / sizeof *lcf)
static void t_link(void) {
  if (!fgl.graphicsPipelineLibrary) {
    skip("link", "no VK_EXT_graphics_pipeline_library");
    return;
  }
  VkPhysicalDeviceGraphicsPipelineLibraryPropertiesEXT gp = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_PROPERTIES_EXT};
  vkGetPhysicalDeviceProperties2(pd, &(VkPhysicalDeviceProperties2){VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &gp});
  // the same pipelines, whatever ran before
  seed_ = getenv("SEED") ? atoi(getenv("SEED")) : 1;
  enum { NV = 24, ST = 16 };
  const int n = getenv("LINKS") ? atoi(getenv("LINKS")) : 200, verbose = !!getenv("VERBOSE");
  static Img im[LFN][2][3], ds[2];
  static uint8_t out[2][3][SZ * SZ * 16];
  char d[300], first[160] = "";
  const VkImageUsageFlags us = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
  // the depth is only checked by what it hides
  for (int s = 0; s < 2; s++) {
    VkMemoryRequirements mr;
    VkDeviceMemory m;
    CK(vkCreateImage(dev,
                     &(VkImageCreateInfo){VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
                                          .format = VK_FORMAT_D32_SFLOAT, .extent = {SZ, SZ, 1}, .mipLevels = 1,
                                          .arrayLayers = 1, .samples = s ? 4 : 1,
                                          .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT},
                     0, &ds[s].i));
    vkGetImageMemoryRequirements(dev, ds[s].i, &mr);
    CK(vkAllocateMemory(dev, &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size, mtype(mr.memoryTypeBits, 0)}, 0, &m));
    CK(vkBindImageMemory(dev, ds[s].i, m, 0));
    CK(vkCreateImageView(dev,
                         &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = ds[s].i,
                                                  .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = VK_FORMAT_D32_SFLOAT,
                                                  .subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1}},
                         0, &ds[s].v));
  }
  VkDescriptorPool po;
  VkDescriptorSet se;
  CK(vkCreateDescriptorPool(dev,
                            &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, 0, 1, 1,
                                                          &(VkDescriptorPoolSize){VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}},
                            0, &po));
  CK(vkAllocateDescriptorSets(
      dev, &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, po, 1, &sl0}, &se));
  Buf tab = buf(256), vb = buf(NV * ST * 4), pb = buf(3 * SZ * SZ * 16);
  for (int i = 0; i < 64; i++) ((float*)tab.p)[i] = (rnd_() % 1000) / 1000.f;
  vkUpdateDescriptorSets(dev, 1,
                         &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, se, 0, 0, 1,
                                                 VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 0,
                                                 &(VkDescriptorBufferInfo){tab.b, 0, 256}},
                         0, 0);
  int usable[sizeof lat / sizeof *lat];
  for (size_t i = 0; i < sizeof lat / sizeof *lat; i++) {
    VkFormatProperties2 fp = {VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2};
    vkGetPhysicalDeviceFormatProperties2(pd, lat[i].f, &fp);
    usable[i] = !!(fp.formatProperties.bufferFeatures & VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT);
  }
  int bad = 0, dark = 0, fast = 0, near_ = 0;
  double tl = 0, tk = 0, tc = 0, worst = 0;
  for (int r = 0; r < n; r++) {
    // what goes with what: some have other varyings
    const int vs = r ? rnd_() % 6 : 0;
    int f = vs == 1 ? (rnd_() % 2 ? 1 : 3) : vs == 5 ? (rnd_() % 3 ? 13 : 3) : rnd_() % 13;
    if (vs != 1 && f == 1) f = 0;
    if (!r) f = 14;  // only once, because it takes long to compile
    const int dual = f == 6, ms = v10.features.sampleRateShading && rnd_() % 4 == 0, depth = f == 10 || f == 11 || rnd_() % 3 == 0,
              nofs = depth && rnd_() % 6 == 0;
    const int nt = nofs || f == 10 ? 1 : dual ? 1 : 1 + rnd_() % 3;
    int tf[3], at[3];
    Pso* p = pso(lvs[vs].c, lvs[vs].s, lfs[f].c, lfs[f].s);
    // the vertices
    for (int i = 0; i < 4; i++) {
      do at[i ? i - 1 : 0] = rnd_() % (sizeof lat / sizeof *lat);
      while (!usable[at[i ? i - 1 : 0]]);
    }
    for (int i = 0; i < NV; i++) {
      float* x = (float*)((char*)vb.p + i * ST * 4);
      x[0] = (rnd_() % 2000) / 1000.f - 1, x[1] = (rnd_() % 2000) / 1000.f - 1, x[2] = 0, x[3] = 0.5f;
      for (int j = 0; j < 3; j++) {
        void* w = &x[4 + j * 4];
        for (int c = 0; c < 4; c++) {
          if (lat[at[j]].kind == 0) ((float*)w)[c] = (rnd_() % 1000) / 1000.f;
          else if (lat[at[j]].kind == 1) ((uint16_t*)w)[c * 2] = rnd_() % 0x3c00, ((uint16_t*)w)[c * 2 + 1] = rnd_() % 0x3c00;
          else ((uint32_t*)w)[c] = rnd_() * 2654435761u;
        }
      }
    }
    p->vb[0].stride = ST * 4;
    p->va[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
    p->va[1] = (VkVertexInputAttributeDescription){2, 0, lat[at[0]].f, 16};
    p->va[2] = (VkVertexInputAttributeDescription){3, 0, lat[at[1]].f, 32};
    p->va[3] = (VkVertexInputAttributeDescription){5, 0, lat[at[2]].f, 48};
    if (rnd_() % 2) {  // more than what the shader reads
      p->va[4] = (VkVertexInputAttributeDescription){1, 0, VK_FORMAT_R8G8B8A8_UNORM, 4};
      p->va[5] = (VkVertexInputAttributeDescription){7, 0, VK_FORMAT_R32G32_SFLOAT, 8};
      p->vi.vertexAttributeDescriptionCount = 6;
    }
    // the attachments
    p->cs.attachmentCount = p->ri.colorAttachmentCount = nt;
    const int logic = !dual && v10.features.logicOp && rnd_() % 8 == 0;
    for (int i = 0; i < nt; i++) {
      tf[i] = rnd_() % LFN;
      if (tf[i] == 3 && i) tf[i] = 0;  // so that they fit
      if (dual || logic) tf[i] = rnd_() % 2;
      p->f[i] = lcf[tf[i]];
      p->ba[i].colorWriteMask = rnd_() % 3 ? 15 : rnd_() % 16;
      if ((dual || rnd_() % 2) && tf[i] != 3 && tf[i] != 4) {
        static const VkBlendFactor bf[] = {VK_BLEND_FACTOR_ZERO,           VK_BLEND_FACTOR_ONE,
                                           VK_BLEND_FACTOR_SRC_ALPHA,      VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                                           VK_BLEND_FACTOR_DST_COLOR,      VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA,
                                           VK_BLEND_FACTOR_CONSTANT_COLOR, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA,
                                           VK_BLEND_FACTOR_SRC1_COLOR,     VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA};
        const int nb = dual ? 10 : 8;
        p->ba[i].blendEnable = 1;
        p->ba[i].srcColorBlendFactor = bf[rnd_() % nb], p->ba[i].dstColorBlendFactor = bf[rnd_() % nb];
        p->ba[i].srcAlphaBlendFactor = bf[rnd_() % nb], p->ba[i].dstAlphaBlendFactor = bf[rnd_() % nb];
        p->ba[i].colorBlendOp = rnd_() % 5, p->ba[i].alphaBlendOp = rnd_() % 5;
      }
      if (!im[tf[i]][ms][i].i) im[tf[i]][ms][i] = image(p->f[i], ms ? 4 : 1, us, 0);
      if (ms && !im[tf[i]][0][i].i) im[tf[i]][0][i] = image(p->f[i], 1, us, 0);
    }
    // what this shader doesn't write is undefined
    if (f == 7)
      for (int i = 0; i < nt; i++) p->ba[i].blendEnable = 0, p->ba[i].colorWriteMask &= "\3\0\1"[i];
    if (f == 8 && r % 2) p->ba[0].colorWriteMask = 0;
    if (!v10.features.independentBlend)
      for (int i = 1; i < nt; i++) p->ba[i] = p->ba[0];
    p->cs.logicOpEnable = logic, p->cs.logicOp = rnd_() % 16;
    for (int i = 0; i < 4; i++) p->cs.blendConstants[i] = (rnd_() % 100) / 100.f;
    p->ms.rasterizationSamples = ms ? 4 : 1;
    if (ms && rnd_() % 3 == 0) p->ms.sampleShadingEnable = 1, p->ms.minSampleShading = 1;
    if (ms && !nofs && f != 10 && f != 7 && rnd_() % 3 == 0) p->ms.alphaToCoverageEnable = 1;
    VkPipelineDepthStencilStateCreateInfo dss = {VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
                                                 .depthTestEnable = depth, .depthWriteEnable = depth,
                                                 .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL};
    p->gp.pDepthStencilState = &dss;
    if (depth) p->ri.depthAttachmentFormat = VK_FORMAT_D32_SFLOAT;
    p->rs.depthClampEnable = v10.features.depthClamp && rnd_() % 4 == 0;
    p->ia.topology = rnd_() % 5 ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    p->dy[0] = VK_DYNAMIC_STATE_BLEND_CONSTANTS;
    if (nofs) {
      p->gp.stageCount = 1;
      p->ba[0].colorWriteMask = 0;
    }
    // what shows the depth, when the pipeline doesn't write any colour
    Pso* sh = 0;
    if (nofs || f == 10) {
      sh = pso(color_vert, sizeof color_vert, color_frag, sizeof color_frag);
      sh->vb[0].stride = ST * 4;
      sh->va[1].offset = 16;
      sh->va[2].format = VK_FORMAT_R32_SFLOAT, sh->va[2].offset = 8;
      sh->va[3].offset = 12;
      sh->ri = p->ri, sh->ri.pColorAttachmentFormats = sh->f, sh->f[0] = p->f[0];
      sh->ms.rasterizationSamples = p->ms.rasterizationSamples;
      sh->gp.pDepthStencilState = &dss;
    }
    // the libraries, the link without compiling, and the one that compiles
    VkPipeline g[2] = {0}, show = 0;
    split = 1 + rnd_() % 5;
    const int how = split;
    static const uint8_t parts[6][4] = {{0}, {L_VI, L_PR, L_FS, L_FO}, {L_FO | L_FS, L_VI | L_PR}, {L_PR | L_FS | L_FO, L_VI}, {L_VI | L_FO, L_PR | L_FS}, {L_VI, L_FS, L_PR, L_FO}};
    VkPipeline l[4];
    int nl = 0;
    split = 0;
    double t = now();
    for (; nl < 4 && parts[how][nl]; nl++) l[nl] = library_(p, parts[how][nl], 0, 0, 0);
    tl += now() - t;
    VkPipelineLibraryCreateInfoKHR li = {VK_STRUCTURE_TYPE_PIPELINE_LIBRARY_CREATE_INFO_KHR, 0, nl, l};
    VkGraphicsPipelineCreateInfo gi = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &li, VK_PIPELINE_CREATE_FAIL_ON_PIPELINE_COMPILE_REQUIRED_BIT, .layout = pl0};
    t = now();
    VkResult vr = vkCreateGraphicsPipelines(dev, 0, 1, &gi, 0, &g[1]);
    t = now() - t;
    if (vr == VK_PIPELINE_COMPILE_REQUIRED) {
      if (verbose) printf("pipeline %d: shaders %d %d%s, split %d, compiles when it links\n", r, vs, f, nofs ? " (none)" : "", how);
      gi.flags = 0;
      CK(vkCreateGraphicsPipelines(dev, 0, 1, &gi, 0, &g[1]));
    } else {
      CK(vr);
      fast++, tk += t;
      if (t > worst) worst = t;
      // compiled whole, with the same libraries, isn't what an application does
      t = now();
      CK(vkCreateGraphicsPipelines(dev, 0, 1, &p->gp, 0, &g[0]));
      tc += now() - t;
    }
    if (!g[0]) CK(vkCreateGraphicsPipelines(dev, 0, 1, &p->gp, 0, &g[0]));
    if (sh) CK(vkCreateGraphicsPipelines(dev, 0, 1, &sh->gp, 0, &show));
    for (int k = 0; k < 2; k++) {
      VkRenderingAttachmentInfo ca[3], da = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = ds[ms].v,
                                             .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                             .clearValue.depthStencil.depth = 1};
      memset(pb.p, 0, pb.sz);
      begin();
      vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, 0, 0, 0, 1,
                           &(VkImageMemoryBarrier){VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0,
                                                   VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
                                                   VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, -1u, -1u, ds[ms].i,
                                                   {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1}});
      for (int i = 0; i < nt; i++) {
        general(im[tf[i]][0][i].i);
        if (ms) general(im[tf[i]][1][i].i);
        ca[i] = (VkRenderingAttachmentInfo){VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = im[tf[i]][ms][i].v,
                                            .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                                            .clearValue.color = {{0.25f, 0.5f, 0.75f, 0.5f}}};
        if (ms) ca[i].resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT, ca[i].resolveImageView = im[tf[i]][0][i].v,
                ca[i].resolveImageLayout = VK_IMAGE_LAYOUT_GENERAL;
      }
      vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, 0, 0, {{0, 0}, {SZ, SZ}}, 1, 0, nt, ca,
                                                 depth ? &da : 0});
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g[k]);
      vkCmdBindVertexBuffers(cb, 0, 1, &vb.b, &(VkDeviceSize){0});
      vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pl0, 0, 1, &se, 0, 0);
      vkCmdPushConstants(cb, pl0, VK_SHADER_STAGE_ALL, 0, 16, (float[]){p->rs.depthClampEnable ? 0.9f : 0.3f, 0.2f, 0, 0});
      vkCmdDraw(cb, NV, 1 + r % 2, 0, r % 3);
      if (sh) {
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, show);
        vkCmdDraw(cb, NV, 1, 0, 0);
      }
      vkCmdEndRendering(cb);
      barrier();
      for (int i = 0; i < nt; i++)
        vkCmdCopyImageToBuffer(cb, im[tf[i]][0][i].i, VK_IMAGE_LAYOUT_GENERAL, pb.b, 1,
                               &(VkBufferImageCopy){i * SZ * SZ * 16, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                                    .imageExtent = {SZ, SZ, 1}});
      if (verbose && f == 14)
        printf("pipeline %d: shaders %d %d, split %d, %d attachments, %d samples%s, depth %d, blend %d %d %d, formats %d %d %d, masks %x %x %x, compiled in %.0f ms, libraries %.0f ms, %s\n", r, vs, f, how, nt,
               ms ? 4 : 1, p->ms.sampleShadingEnable ? " (all shaded)" : "", depth, p->ba[0].blendEnable, p->ba[1].blendEnable, p->ba[2].blendEnable, tf[0], tf[1], tf[2],
               p->ba[0].colorWriteMask, p->ba[1].colorWriteMask, p->ba[2].colorWriteMask, tc, tl, k ? "linked" : "whole"), fflush(stdout);
      t = now();
      end();
      if (verbose && f == 14) printf("  %.2f ms in the GPU\n", now() - t), fflush(stdout);
      for (int i = 0; i < nt; i++) memcpy(out[k][i], (char*)pb.p + i * SZ * SZ * 16, SZ * SZ * 16);
    }
    // the compiler can round in another way when it sees both shaders, so some pixels can differ a little
    int wrong = 0, lit = 0, off = 0;
    for (int i = 0; i < nt; i++) {
      const int bpp = lcs[tf[i]];
      for (int j = 0; j < SZ * SZ; j++) {
        const uint8_t *a = out[0][i] + j * bpp, *b = out[1][i] + j * bpp;
        lit += !!memcmp(a, out[0][i], bpp);
        if (!memcmp(a, b, bpp)) continue;
        int far = 0;
        if (tf[i] == 2)
          for (int c = 0; c < 4; c++) far |= abs(((int16_t*)a)[c] - ((int16_t*)b)[c]) > 4;
        else if (tf[i] == 3 || tf[i] == 4)
          for (int c = 0; c < bpp / 4; c++) far |= fabsf(((float*)a)[c] - ((float*)b)[c]) > 1e-4f;
        else if (tf[i] == 5)
          for (int c = 0; c < 4; c++) far |= abs((int)(*(uint32_t*)a >> c * 10 & (c < 3 ? 1023 : 3)) - (int)(*(uint32_t*)b >> c * 10 & (c < 3 ? 1023 : 3))) > 1;
        else if (tf[i] == 6) far = 1;
        else
          for (int c = 0; c < bpp; c++) far |= abs(a[c] - b[c]) > 1 || logic;
        wrong += far, off += !far;
      }
    }
    near_ += !!off;
    dark += !lit;
    if (wrong && (!bad++ || verbose)) {
      char s[160];
      snprintf(s, sizeof s, "pipeline %d (shaders %d %d%s, split %d, %d attachments, %d samples, depth %d): %d pixels", r, vs, f,
               nofs ? " (none)" : "", how, nt, ms ? 4 : 1, depth, wrong);
      if (!*first) snprintf(first, sizeof first, "; first: %.140s", s);
      if (verbose && !nogpu) puts(s);
    }
    vkDestroyPipeline(dev, g[0], 0), vkDestroyPipeline(dev, g[1], 0);
    if (sh) vkDestroyPipeline(dev, show, 0), free(sh);
    while (nl--) vkDestroyPipeline(dev, l[nl], 0);
    free(p);
  }
  snprintf(d, sizeof d, "%d of %d pipelines differ, %d only round in another way, %d don't draw anything%s", bad, n, near_, dark, first);
  res("link", !nogpu && (bad || dark * 4 > n), d);
  snprintf(d, sizeof d, "%d of %d linked without compiling: %.3f ms each (the slowest %.3f), %.2f ms compiled whole, %.2f ms for the libraries", fast, n,
           fast ? tk / fast : 0, worst, fast ? tc / fast : 0, tl / n);
  res("link", gp.graphicsPipelineLibraryFastLinking && !fast, d);
  buf_free(&vb), buf_free(&tab), buf_free(&pb);
}

// ---- the same render with several samples gives the same pixels, also at the centroid
static void t_centroid(void) {
  enum { NV = 24, R = 400 };
  Img ms = image(VK_FORMAT_R32G32B32A32_SFLOAT, 4, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, 0);
  Img im = image(VK_FORMAT_R32G32B32A32_SFLOAT, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, 0);
  Buf vb = buf(NV * 64), pb = buf(SZ * SZ * 16);
  static uint8_t ref[SZ * SZ * 16];
  float* v = vb.p;
  srand(3);
  for (int i = 0; i < NV; i++)
    for (int c = 0; c < 16; c++) v[i * 16 + c] = c < 2 ? rand() % 2000 / 1000.f - 1 : c < 4 ? 0.5f : rand() % 1000 / 1000.f;
  Pso* p = pso(lvs[0].c, lvs[0].s, lfs[4].c, lfs[4].s);
  p->vb[0].stride = 64;
  p->va[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
  p->va[1] = (VkVertexInputAttributeDescription){2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 16};
  p->va[2] = (VkVertexInputAttributeDescription){3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 32};
  p->va[3] = (VkVertexInputAttributeDescription){5, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 48};
  p->f[0] = VK_FORMAT_R32G32B32A32_SFLOAT;
  p->ms.rasterizationSamples = 4;
  VkPipeline g = pipe_(p);
  free(p);
  int bad = 0;
  for (int r = 0; r < R; r++) {
    begin();
    general(ms.i), general(im.i);
    VkRenderingAttachmentInfo ca = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = ms.v, .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
                                    .resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT, .resolveImageView = im.v,
                                    .resolveImageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                    .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
    vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, 0, 0, {{0, 0}, {SZ, SZ}}, 1, 0, 1, &ca});
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, g);
    vkCmdBindVertexBuffers(cb, 0, 1, &vb.b, &(VkDeviceSize){0});
    vkCmdPushConstants(cb, pl0, VK_SHADER_STAGE_ALL, 0, 16, (float[4]){0.3f, 0.2f});
    vkCmdDraw(cb, NV, 1, 0, 0);
    vkCmdEndRendering(cb);
    barrier();
    vkCmdCopyImageToBuffer(cb, im.i, VK_IMAGE_LAYOUT_GENERAL, pb.b, 1,
                           &(VkBufferImageCopy){.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {SZ, SZ, 1}});
    end();
    if (!r) memcpy(ref, pb.p, sizeof ref);
    bad += !!memcmp(ref, pb.p, sizeof ref);
  }
  char d[100];
  snprintf(d, sizeof d, "4 samples: %d of %d renders differ from the first", bad, R - 1);
  res("centroid", !nogpu && bad, d);
  vkDestroyPipeline(dev, g, 0);
  buf_free(&vb), buf_free(&pb);
}

static const struct {
  const char* n;
  void (*f)(void);
} tests[] = {{"pcache", t_pcache}, {"cached", t_cached}, {"multi", t_multi}, {"order", t_order},
             {"dynamic", t_dyn},   {"range", t_clip},   {"libs", t_libs},   {"msrtss", t_ms},
             {"levels", t_lvl}, {"attributes", t_attr}, {"merge", t_merge},
             {"half", t_half},   {"spill", t_spill}, {"masked", t_masked}, {"link", t_link},
             {"centroid", t_centroid}};

int main(int ac, char** av) {
  nogpu = !!getenv("NOGPU");
  if (getenv("SPLIT")) split_all = atoi(getenv("SPLIT"));
  void* h = dlopen(getenv("VKLIB") ? getenv("VKLIB") : "libvulkan.so.1", RTLD_NOW);
  if (!h) {
    puts(dlerror());
    return 2;
  }
  PFN_vkGetInstanceProcAddr gi = (void*)dlsym(h, "vk_icdGetInstanceProcAddr");
  if (!gi) gi = (void*)dlsym(h, "vkGetInstanceProcAddr");
  VkInstance in;
  CK(((PFN_vkCreateInstance)gi(0, "vkCreateInstance"))(
      &(VkInstanceCreateInfo){VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                              .pApplicationInfo = &(VkApplicationInfo){VK_STRUCTURE_TYPE_APPLICATION_INFO,
                                                                       .apiVersion = VK_API_VERSION_1_3}},
      0, &in));
#define X(n) n = (PFN_##n)gi(in, #n);
  FN(X)
#undef X
  uint32_t n = 1;
  vkEnumeratePhysicalDevices(in, &n, &pd);
  if (!n) {
    puts("ERR no device");
    return 2;
  }
  VkPhysicalDeviceProperties2 pr = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
  vkGetPhysicalDeviceProperties2(pd, &pr);
  printf("DEV %s\n", pr.properties.deviceName);
  strcpy(device, pr.properties.deviceName);
  vkGetPhysicalDeviceMemoryProperties(pd, &mp);
  nep = 512;
  vkEnumerateDeviceExtensionProperties(pd, 0, &nep, ep);
  // all of the features that the device has
  static VkPhysicalDeviceVulkan13Features v13 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
  static VkPhysicalDeviceVulkan12Features v12 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &v13};
  static VkPhysicalDeviceVulkan11Features v11 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &v12};
  v10.pNext = &v11;
  void** tail = &v13.pNext;
  const char* xn[32];
  uint32_t nx = 0;
#define EXT(name, st) \
  if (has(name)) xn[nx++] = name, *tail = &st, tail = (void**)&st.pNext;
  static VkPhysicalDeviceMultiDrawFeaturesEXT fmd = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTI_DRAW_FEATURES_EXT};
  EXT("VK_EXT_multi_draw", fmd)
  static VkPhysicalDeviceRasterizationOrderAttachmentAccessFeaturesEXT fro = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_FEATURES_EXT};
  EXT("VK_EXT_rasterization_order_attachment_access", fro)
  static VkPhysicalDeviceDynamicRenderingLocalReadFeaturesKHR flr = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES_KHR};
  EXT("VK_KHR_dynamic_rendering_local_read", flr)
  EXT("VK_EXT_graphics_pipeline_library", fgl)
  if (has("VK_KHR_pipeline_library")) xn[nx++] = "VK_KHR_pipeline_library";
  EXT("VK_EXT_extended_dynamic_state3", fd3)
  EXT("VK_EXT_extended_dynamic_state2", fd2)
  EXT("VK_EXT_vertex_input_dynamic_state", fvi)
  EXT("VK_EXT_depth_clip_control", fcc)
  EXT("VK_EXT_depth_clip_enable", fce)
  EXT("VK_EXT_provoking_vertex", fpv)
  EXT("VK_EXT_line_rasterization", fli)
  EXT("VK_EXT_vertex_attribute_divisor", fdv)
  EXT("VK_EXT_multisampled_render_to_single_sampled", fms)
  EXT("VK_EXT_pipeline_robustness", fpr)
  vkGetPhysicalDeviceFeatures2(pd, &v10);
  float qp = 1;
  CK(vkCreateDevice(
      pd,
      &(VkDeviceCreateInfo){VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &v10, .queueCreateInfoCount = 1,
                            .pQueueCreateInfos =
                                &(VkDeviceQueueCreateInfo){VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                                           .queueCount = 1, .pQueuePriorities = &qp},
                            .enabledExtensionCount = nx, .ppEnabledExtensionNames = xn},
      0, &dev));
#define X(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n);
  FD(X)
#undef X
  vkGetDeviceQueue(dev, 0, 0, &q);
  CK(vkCreateFence(dev, &(VkFenceCreateInfo){VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}, 0, &fe));
  VkCommandPool cp;
  CK(vkCreateCommandPool(dev,
                         &(VkCommandPoolCreateInfo){VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                                    .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT},
                         0, &cp));
  CK(vkAllocateCommandBuffers(
      dev, &(VkCommandBufferAllocateInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, cp, 0, 1}, &cb));
  VkDescriptorSetLayoutBinding lb = {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_ALL};
  CK(vkCreateDescriptorSetLayout(dev,
                                 &(VkDescriptorSetLayoutCreateInfo){
                                     VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 1, &lb},
                                 0, &sl0));
  CK(vkCreatePipelineLayout(
      dev,
      &(VkPipelineLayoutCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 1, &sl0, 1,
                                    &(VkPushConstantRange){VK_SHADER_STAGE_ALL, 0, 128}},
      0, &pl0));
  back = buf(SZ * SZ * 16);
  rt = image(VK_FORMAT_R8G8B8A8_UNORM, 1,
             VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, 0);
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++) {
    int on = ac < 2;
    for (int j = 1; j < ac; j++) on |= !strcmp(av[j], tests[i].n);
    if (on) tests[i].f();
  }
  printf("END fails=%d\n", fails);
  return !!fails;
}
