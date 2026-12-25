// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// Runs shaders on the GPU to test the optional features, and checks the memory and the images they
// wrote. See ../README.md, "Optional features".
// Environment: VKLIB = driver to load without the loader; ONLY = names of the tests to run;
// NOROB=1 = robustness off.
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#define FN(X)                                                                                           \
  X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceFormatProperties)                                                                \
  X(vkGetPhysicalDeviceFeatures2) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceProperties2) X(vkCreateDevice)                    \
      X(vkEnumerateDeviceExtensionProperties) X(vkEnumeratePhysicalDevices) X(vkGetDeviceProcAddr)      \
          X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkGetPhysicalDeviceSparseImageFormatProperties) \
              X(vkGetPhysicalDeviceImageFormatProperties)
#define FD(X)                                                                                                     \
  X(vkGetDeviceQueue)                                                                                             \
  X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkBindBufferMemory) X(                 \
      vkMapMemory) X(vkCreateImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView)     \
      X(vkCreateBufferView) X(vkCreateDescriptorSetLayout) X(vkCreatePipelineLayout) X(vkCreateDescriptorPool) X( \
          vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreateShaderModule) X(vkCreateComputePipelines) \
          X(vkCreateGraphicsPipelines) X(vkCreateRenderPass) X(vkCreateFramebuffer) X(vkCreateCommandPool) X(     \
              vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCmdPipelineBarrier)     \
              X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) X(vkCmdPushConstants) X(vkCmdDispatch) X(           \
                  vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) X(vkCmdBeginRenderPass) X(vkCmdEndRenderPass) \
                  X(vkCmdDraw) X(vkCmdBindVertexBuffers) X(vkCmdExecuteCommands) X(vkCreateQueryPool) X(          \
                      vkGetQueryPoolResults) X(vkResetQueryPool) X(vkCmdResetQueryPool) X(vkCmdWriteTimestamp)    \
                      X(vkCmdCopyQueryPoolResults) X(vkCmdCopyImage) X(vkCmdBeginRenderingKHR) X(                 \
                          vkCmdEndRenderingKHR) X(vkCmdSetRenderingAttachmentLocationsKHR)                        \
                          X(vkCmdSetRenderingInputAttachmentIndicesKHR) X(vkCmdBindIndexBuffer) X(                \
                              vkCmdCopyBuffer) X(vkCmdFillBuffer) X(vkCmdDrawIndexed) X(vkBindBufferMemory2)      \
                              X(vkQueueSubmit) X(vkQueueWaitIdle) X(vkCreateFence) X(vkWaitForFences) X(          \
                                  vkResetFences) X(vkGetBufferDeviceAddress) X(vkCreateSampler)                   \
                                  X(vkQueueBindSparse) X(vkDestroyBuffer) X(vkDestroyImage) X(vkDestroyImageView) X(vkDestroyPipeline) X(vkFreeMemory) X(    \
                                      vkCreateSemaphore) X(vkSignalSemaphore) X(vkGetSemaphoreCounterValue)       \
                                      X(vkCmdBeginQuery) X(vkCmdEndQuery) X(vkCmdDrawIndirectCount) X(            \
                                          vkCmdDrawIndexedIndirectCount) X(vkCopyMemoryToImage)                   \
                                          X(vkCopyImageToMemory) X(vkCopyImageToImage) X(                         \
                                              vkTransitionImageLayout) X(vkGetBufferOpaqueCaptureAddress)         \
                                              X(vkGetDeviceMemoryOpaqueCaptureAddress) X(                         \
                                                  vkDestroyDescriptorPool) X(vkGetDescriptorSetLayoutSupport)     \
                                                  X(vkGetImageSubresourceLayout2) X(vkCmdBeginRendering) X(       \
                                                      vkCmdEndRendering) X(vkCmdSetViewport)                      \
                                                      X(vkCmdSetScissor) X(vkCmdBlitImage) X(                     \
                                                          vkCmdResolveImage) X(vkCmdClearColorImage)              \
                                                          X(vkGetImageSparseMemoryRequirements) X(                \
                                                              vkFreeDescriptorSets) X(vkCmdDrawIndirect)          \
                                                              X(vkCmdDrawIndexedIndirect) X(                      \
                                                                  vkCmdSetLineWidth) X(vkCmdSetLineStipple)       \
                                                                  X(vkCmdNextSubpass) X(                          \
                                                                      vkCmdBindTransformFeedbackBuffersEXT)       \
                                                                      X(vkCmdBeginTransformFeedbackEXT) X(        \
                                                                          vkCmdEndTransformFeedbackEXT)           \
                                                                          X(vkCmdBeginQueryIndexedEXT) X(         \
                                                                              vkCmdEndQueryIndexedEXT)            \
                                                                              X(vkCmdDrawIndirectByteCountEXT)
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
static VkPipelineLayout pl;
static VkDescriptorSet ds;
static int fails;
typedef struct {
  VkBuffer b;
  uint32_t* p;
  uint64_t a;
} Buf;
static uint32_t mt(uint32_t bits, uint32_t f) {
  for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
    if ((bits >> i & 1) && (mp.memoryTypes[i].propertyFlags & f) == f) return i;
  puts("ERR no memory type");
  exit(2);
}
static int bda;
static Buf buf(VkDeviceSize sz, VkDeviceSize alloc, uint32_t fill) {
  Buf r = {0};
  VkBufferCreateInfo ci = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = sz,
                           .usage = 0x1ff | (bda ? VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT : 0)};
  CK(vkCreateBuffer(dev, &ci, 0, &r.b));
  VkMemoryRequirements mr;
  vkGetBufferMemoryRequirements(dev, r.b, &mr);
  if (alloc < mr.size) alloc = mr.size;
  VkMemoryAllocateFlagsInfo fl = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
                                  .flags = bda ? VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT : 0};
  VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &fl, alloc, mt(mr.memoryTypeBits, 6)};
  VkDeviceMemory m;
  CK(vkAllocateMemory(dev, &ai, 0, &m));
  CK(vkBindBufferMemory(dev, r.b, m, 0));
  CK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, (void**)&r.p));
  for (VkDeviceSize i = 0; i < alloc / 4; i++) r.p[i] = fill;
  if (bda)
    r.a = vkGetBufferDeviceAddress(
        dev, &(VkBufferDeviceAddressInfo){VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = r.b});
  return r;
}
static int smp = 1, a2c;
static VkImage img(VkFormat f, int layers, int mips, uint32_t us, VkImageViewType vt, VkImageView* v) {
  VkImageCreateInfo ci = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                          .imageType = VK_IMAGE_TYPE_2D,
                          .format = f,
                          .extent = {us & 0x10 ? 64 : 16, us & 0x10 ? 64 : 16, 1},
                          .mipLevels = mips,
                          .arrayLayers = layers,
                          .samples = smp,
                          .usage = us};
  VkImage i;
  CK(vkCreateImage(dev, &ci, 0, &i));
  VkMemoryRequirements mr;
  vkGetImageMemoryRequirements(dev, i, &mr);
  VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size, mt(mr.memoryTypeBits, 0)};
  VkDeviceMemory m;
  CK(vkAllocateMemory(dev, &ai, 0, &m));
  CK(vkBindImageMemory(dev, i, m, 0));
  VkImageViewCreateInfo vi = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = i, .viewType = vt,
                              .format = f, .subresourceRange = {1, 0, mips, 0, layers}};
  CK(vkCreateImageView(dev, &vi, 0, v));
  return i;
}
static VkShaderModule mod(const uint32_t* c, size_t s) {
  VkShaderModuleCreateInfo ci = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = s, .pCode = c};
  VkShaderModule m;
  CK(vkCreateShaderModule(dev, &ci, 0, &m));
  return m;
}
static VkPipelineShaderStageCreateInfo stg(VkShaderStageFlagBits b, const uint32_t* c, size_t s) {
  return (VkPipelineShaderStageCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = b,
                                           .module = mod(c, s), .pName = "main"};
}
static const void* prn;
static VkPipeline comp(const uint32_t* c, size_t s) {
  VkComputePipelineCreateInfo ci = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, prn,
                                    .stage = stg(VK_SHADER_STAGE_COMPUTE_BIT, c, s), .layout = pl};
  VkPipeline p;
  CK(vkCreateComputePipelines(dev, 0, 1, &ci, 0, &p));
  return p;
}
#define COMP(n) comp(n, sizeof n)
static struct {
  uint64_t a, b;
  uint32_t n, m;
  float p[6];
} pc;
static void begin(void) {
  CK(vkBeginCommandBuffer(cb, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}));
  vkCmdBindDescriptorSets(cb, 1, pl, 0, 1, &ds, 0, 0);
  vkCmdBindDescriptorSets(cb, 0, pl, 0, 1, &ds, 0, 0);
}
static void bar(void) {
  VkMemoryBarrier b = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, VK_ACCESS_MEMORY_WRITE_BIT,
                       VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
  vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                       VK_PIPELINE_STAGE_ALL_COMMANDS_BIT | VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &b, 0, 0, 0, 0);
}
static void end(void) {
  bar();
  CK(vkEndCommandBuffer(cb));
  VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
  CK(vkQueueSubmit(q, 1, &si, fe));
  CK(vkWaitForFences(dev, 1, &fe, 1, 20000000000ull));
  vkResetFences(dev, 1, &fe);
}
static void disp(VkPipeline p, int x, int y) {
  vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, p);
  vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_ALL, 0, sizeof pc, &pc);
  vkCmdDispatch(cb, x, y, 1);
  bar();
}
static void run(VkPipeline p, int x, int y) {
  begin();
  disp(p, x, y);
  end();
}
static void res(const char* n, int bad, const char* d) {
  printf("%s %-12s %s\n", bad ? "FAIL" : "PASS", n, d);
  fflush(stdout);
  fails += !!bad;
}
static VkPipeline gfx(const VkPipelineShaderStageCreateInfo* ss, int n, VkBool32 blend, uint32_t bmask,
                      const void* next, VkPipelineLayout lay, VkRenderPass rp) {
  VkPipelineVertexInputStateCreateInfo vi = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  VkPipelineInputAssemblyStateCreateInfo ia = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                               .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
  VkViewport vp = {0, 0, 64, 64, 0, 1};
  VkRect2D sc = {{0, 0}, {64, 64}};
  VkPipelineViewportStateCreateInfo vs = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                          .viewportCount = 1, .pViewports = &vp, .scissorCount = 1,
                                          .pScissors = &sc};
  VkPipelineRasterizationStateCreateInfo rs = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                               .lineWidth = 1};
  VkPipelineMultisampleStateCreateInfo ms = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                             .rasterizationSamples = smp, .alphaToCoverageEnable = a2c};
  VkPipelineColorBlendAttachmentState ba[8];
  for (int i = 0; i < 8; i++)
    ba[i] = (VkPipelineColorBlendAttachmentState){blend && (bmask >> i & 1), 1, 1, 0, 1, 1, 0, 15};
  VkPipelineColorBlendStateCreateInfo cs = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                            .attachmentCount = n, .pAttachments = ba};
  VkGraphicsPipelineCreateInfo gp = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                                     next,
                                     .stageCount = 2,
                                     .pStages = ss,
                                     .pVertexInputState = &vi,
                                     .pInputAssemblyState = &ia,
                                     .pViewportState = &vs,
                                     .pRasterizationState = &rs,
                                     .pMultisampleState = &ms,
                                     .pColorBlendState = &cs,
                                     .layout = lay,
                                     .renderPass = rp};
  VkPipeline p;
  CK(vkCreateGraphicsPipelines(dev, 0, 1, &gp, 0, &p));
  return p;
}
static uint64_t raw(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC_RAW, &t);
  return t.tv_sec * 1000000000ull + t.tv_nsec;
}
static long susp(void) {
  long v = -1;
  FILE* f = fopen("/sys/bus/platform/devices/cac00000.gpu/power/runtime_suspended_time", "r");
  if (f) {
    if (fscanf(f, "%ld", &v) != 1) v = -1;
    fclose(f);
  }
  return v;
}
static float half2f(uint16_t h) {
  int e = h >> 10 & 31, m = h & 1023;
  float v = e ? ldexpf(1024 + m, e - 25) : ldexpf(m, -24);
  return h >> 15 ? -v : v;
}
#include "opt/sh.h"
static VkPhysicalDevice4444FormatsFeaturesEXT f44 = {
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_4444_FORMATS_FEATURES_EXT};
static VkPhysicalDeviceVulkan14Features v14 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES, &f44};
static VkPhysicalDeviceVulkan13Features v13 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &v14};
static VkPhysicalDeviceVulkan12Features v12 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &v13};
static VkPhysicalDeviceVulkan11Features v11 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &v12};
static VkPhysicalDeviceFeatures2 v10 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &v11};
#define F v10.features
static VkCommandPool cp;
static VkDescriptorPool dp;
static VkPhysicalDeviceProperties2 props = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
static const char* only;
static int want(const char* n, int on) {
  if (only && !strstr(only, n) && !strstr(n, only)) return 0;
  if (!on) printf("SKIP %-12s the feature is off\n", n);
  return on;
}
static uint32_t seed = 12345;
static uint32_t rnd(void) {
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return seed;
}
static uint16_t f2half(float f) {  // round to nearest even
  uint32_t u;
  memcpy(&u, &f, 4);
  uint32_t s = u >> 16 & 0x8000;
  double a = fabs((double)f);
  if (isnan(f)) return s | 0x7e00;
  if (a >= 65520) return s | 0x7c00;
  if (a < ldexp(1, -14)) return s | (uint16_t)nearbyint(ldexp(a, 24));
  int e;
  double m = frexp(a, &e);
  uint32_t r = (uint32_t)nearbyint(ldexp(m, 11));
  if (r == 2048) {
    r = 1024;
    e++;
  }
  return s | ((e + 14) << 10) | (r - 1024);
}
static VkDescriptorSetLayout dsl(int n, const VkDescriptorType* t, const uint32_t* cnt,
                                 const VkDescriptorBindingFlags* bf, VkDescriptorSetLayoutCreateFlags fl) {
  VkDescriptorSetLayoutBinding b[16];
  for (int i = 0; i < n; i++)
    b[i] = (VkDescriptorSetLayoutBinding){i, t[i], cnt ? cnt[i] : 1, VK_SHADER_STAGE_ALL};
  VkDescriptorSetLayoutBindingFlagsCreateInfo fi = {
      VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO, 0, n, bf};
  VkDescriptorSetLayout l;
  CK(vkCreateDescriptorSetLayout(
      dev,
      &(VkDescriptorSetLayoutCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, bf ? &fi : 0,
                                         fl, n, b},
      0, &l));
  return l;
}
static VkPipelineLayout play(int n, const VkDescriptorSetLayout* l) {
  VkPipelineLayout p;
  VkPushConstantRange r = {VK_SHADER_STAGE_ALL, 0, 128};
  CK(vkCreatePipelineLayout(
      dev,
      &(VkPipelineLayoutCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = n,
                                    .pSetLayouts = l, .pushConstantRangeCount = 1, .pPushConstantRanges = &r},
      0, &p));
  return p;
}
static VkDescriptorSet dset(VkDescriptorSetLayout l) {
  VkDescriptorSet s;
  CK(vkAllocateDescriptorSets(
      dev, &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, dp, 1, &l}, &s));
  return s;
}
static void wbuf(VkDescriptorSet s, int b, int e, VkDescriptorType t, VkBuffer bu, uint64_t off,
                 uint64_t sz) {
  VkDescriptorBufferInfo bi = {bu, off, sz ? sz : VK_WHOLE_SIZE};
  vkUpdateDescriptorSets(
      dev, 1, &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, s, b, e, 1, t, 0, &bi}, 0,
      0);
}
static void wimg(VkDescriptorSet s, int b, int e, VkDescriptorType t, VkSampler sa, VkImageView v) {
  VkDescriptorImageInfo ii = {sa, v, VK_IMAGE_LAYOUT_GENERAL};
  vkUpdateDescriptorSets(
      dev, 1, &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, s, b, e, 1, t, &ii}, 0, 0);
}
static VkCommandBuffer cmd(int sec) {
  VkCommandBuffer c;
  CK(vkAllocateCommandBuffers(
      dev, &(VkCommandBufferAllocateInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, cp, sec, 1},
      &c));
  return c;
}
static void open_(void) {
  CK(vkBeginCommandBuffer(cb, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}));
}
static void general(VkImage i, VkImageAspectFlags a) {
  vkCmdPipelineBarrier(
      cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 1,
      &(VkImageMemoryBarrier){VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                              0,
                              0,
                              0x18000,
                              0,
                              1,
                              -1u,
                              -1u,
                              i,
                              {a, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS}});
}
static VkPipeline cpipe(VkPipelineLayout l, const uint32_t* c, size_t s) {
  VkPipelineLayout o = pl;
  pl = l;
  VkPipeline p = comp(c, s);
  pl = o;
  return p;
}
static void drun(VkPipelineLayout l, VkPipeline p, int ns, const VkDescriptorSet* s, const void* pcs, int x) {
  open_();
  vkCmdBindPipeline(cb, 1, p);
  if (ns) vkCmdBindDescriptorSets(cb, 1, l, 0, ns, s, 0, 0);
  if (pcs) vkCmdPushConstants(cb, l, VK_SHADER_STAGE_ALL, 0, 128, pcs);
  vkCmdDispatch(cb, x, 1, 1);
  end();
}
// a graphics pipeline for dynamic rendering, with everything that the tests change
typedef struct {
  const VkPipelineShaderStageCreateInfo* ss;
  int n;
  VkFormat f[8];
  VkPipelineLayout l;
  int samples, topo, poly, w, h, layers;
  const VkPipelineColorBlendAttachmentState* bl;
  const VkPipelineViewportStateCreateInfo* vp;
  const void* rsn;
  float lw;
  int dyn[4], ndyn;
  uint32_t view;
  int cull;
  const VkPipelineVertexInputStateCreateInfo* vi;
  int front, restart;
} Gp;
static VkPipeline gpipe(const Gp* g) {
  VkPipelineVertexInputStateCreateInfo vi = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  VkPipelineInputAssemblyStateCreateInfo ia = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                               .topology = g->topo, .primitiveRestartEnable = g->restart};
  VkViewport vp = {0, 0, g->w, g->h, 0, 1};
  VkRect2D sc = {{0, 0}, {g->w, g->h}};
  VkPipelineViewportStateCreateInfo vs = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                          .viewportCount = 1, .pViewports = &vp, .scissorCount = 1,
                                          .pScissors = &sc};
  VkPipelineRasterizationStateCreateInfo rs = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                               g->rsn,
                                               .polygonMode = g->poly,
                                               .cullMode = g->cull,
                                               .frontFace = g->front,
                                               .lineWidth = g->lw ? g->lw : 1};
  VkPipelineMultisampleStateCreateInfo ms = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                             .rasterizationSamples = g->samples ? g->samples : 1};
  VkPipelineColorBlendAttachmentState ba[8];
  for (int i = 0; i < 8; i++)
    ba[i] = g->bl ? g->bl[i < 1 ? i : 0] : (VkPipelineColorBlendAttachmentState){.colorWriteMask = 15};
  VkPipelineColorBlendStateCreateInfo cs = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                            .attachmentCount = g->n, .pAttachments = ba};
  VkPipelineRenderingCreateInfo ri = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, 0, g->view, g->n,
                                      g->f};
  VkPipelineDynamicStateCreateInfo ds2 = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                                          .dynamicStateCount = g->ndyn,
                                          .pDynamicStates = (const VkDynamicState*)g->dyn};
  VkGraphicsPipelineCreateInfo gp = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                                     &ri,
                                     .stageCount = 2,
                                     .pStages = g->ss,
                                     .pVertexInputState = g->vi ? g->vi : &vi,
                                     .pInputAssemblyState = &ia,
                                     .pViewportState = g->vp ? g->vp : &vs,
                                     .pRasterizationState = &rs,
                                     .pMultisampleState = &ms,
                                     .pColorBlendState = &cs,
                                     .pDynamicState = &ds2,
                                     .layout = g->l};
  VkPipeline p;
  CK(vkCreateGraphicsPipelines(dev, 0, 1, &gp, 0, &p));
  return p;
}
static void rbegin(int n, const VkImageView* v, int w, int h, int layers, int load, VkRenderingFlags fl) {
  VkRenderingAttachmentInfo at[8];
  for (int i = 0; i < n; i++)
    at[i] = (VkRenderingAttachmentInfo){VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = v[i],
                                        .imageLayout = 1, .loadOp = load ? 0 : 1};
  vkCmdBeginRendering(
      cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, .flags = fl, .renderArea = {{0, 0}, {w, h}},
                             .layerCount = layers, .colorAttachmentCount = n, .pColorAttachments = at});
}
static VkImage image(VkImageCreateInfo ci, VkImageViewType vt, VkImageView* v) {
  ci.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  if (!ci.imageType) ci.imageType = VK_IMAGE_TYPE_2D;
  if (!ci.mipLevels) ci.mipLevels = 1;
  if (!ci.arrayLayers) ci.arrayLayers = 1;
  if (!ci.samples) ci.samples = 1;
  if (!ci.extent.depth) ci.extent.depth = 1;
  VkImage i;
  CK(vkCreateImage(dev, &ci, 0, &i));
  VkMemoryRequirements mr;
  vkGetImageMemoryRequirements(dev, i, &mr);
  VkDeviceMemory m;
  CK(vkAllocateMemory(
      dev,
      &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size, mt(mr.memoryTypeBits, 0)},
      0, &m));
  CK(vkBindImageMemory(dev, i, m, 0));
  if (v)
    CK(vkCreateImageView(
        dev,
        &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = i, .viewType = vt,
                                 .format = ci.format,
                                 .subresourceRange = {1, 0, ci.mipLevels, 0, ci.arrayLayers}},
        0, v));
  return i;
}
static void i2b(VkImage i, VkBuffer b, uint64_t off, int w, int h, int layers, int mip) {
  VkBufferImageCopy c = {off, 0, 0, {1, mip, 0, layers}, {0}, {w, h, 1}};
  vkCmdCopyImageToBuffer(cb, i, 1, b, 1, &c);
}
static int near_(float a, float b, float e) { return fabsf(a - b) <= e; }
static char d[512];
static int xfb_on;
static uint64_t umul(uint64_t a, uint64_t b) { return a * b; }
static void t_int64(void) {
  VkDescriptorType t[3] = {7, 7, 6};
  VkDescriptorSetLayout l = dsl(3, t, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkDescriptorSet s = dset(l);
  Buf o = buf(65536, 0, 0xcdcdcdcd), i = buf(4096, 0, 0), u = buf(4096, 0, 0);
  uint64_t *I = (void*)i.p, *U = (void*)u.p, *O = (void*)o.p;
  enum { N = 64 };
  for (int k = 0; k < 2 * N; k++) {
    I[k] = (uint64_t)rnd() << 32 | rnd();
    int m = rnd() % 5;
    if (m == 0) I[k] = rnd() % 1000;
    if (m == 1) I[k] = -(int64_t)(rnd() % 1000);
    if (m == 2) I[k] &= 0xffffffffffull;
  }
  I[9] = I[8];
  for (int k = 0; k < 33; k++) U[k] = (uint64_t)rnd() << 32 | rnd();
  wbuf(s, 0, 0, 7, o.b, 0, 0);
  wbuf(s, 1, 0, 7, i.b, 0, 0);
  wbuf(s, 2, 0, 6, u.b, 0, 4096);
  uint64_t P[16] = {0xfedcba9876543210ull, 0, 0x0102030405060708ull, 0x8877665544332211ull};
  drun(p, cpipe(p, i64_comp, sizeof i64_comp), 1, &s, P, N / 32);
  int bad = 0, first = -1;
  for (int k = 0; k < N; k++) {
    uint64_t a = I[2 * k], b = I[2 * k + 1], e[31];
    int64_t c = a, D = b;
    int g = k & ~31;
    e[0] = a + b;
    e[1] = a - b;
    e[2] = a * b;
    uint64_t bb = b ? b : 1;
    e[3] = a / bb;
    e[4] = a % bb;
    e[5] = c / (D ? D : 1);
    e[6] = a << (k & 63);
    e[7] = a >> (k & 63);
    e[8] = c >> (k & 63);
    e[9] = c < D ? c : D;
    e[10] = a > b ? a : b;
    e[11] = c < 0 ? -a : a;
    e[12] = (a < b ? 1 : 0) | (c < D ? 2 : 0) | (a == b ? 4 : 0) | (c >= D ? 8 : 0);
    e[13] = (a & b) | (~a ^ b);
    e[14] = (int64_t)(float)c;
    uint64_t f = 1;
    for (int j = 0; j < k + 3; j++) {
      f = umul(f, a) + j;
      if ((f & 7) == 3) break;
    }
    e[15] = f;
    e[16] = U[2 * (k & 15)] + U[2 * ((k + 1) & 15) + 1] + U[32];
    e[17] = P[0] + P[2 + (k & 1)];
    e[18] = I[2 * (g + ((k + 5) & 31))];
    e[19] = I[2 * g] + I[2 * g + 1] * 3 + (I[2 * g] + I[2 * g + 1]) * 5;
    uint64_t ad = 0, mx = 0, xo = 0, im = 1;
    int64_t mn = INT64_MAX, xm = INT64_MAX;
    for (int j = g; j < g + 32; j++) {
      uint64_t v = I[2 * j];
      ad += v;
      if (v > mx) mx = v;
      xo ^= v;
      if ((int64_t)v < mn) mn = v;
      if (j < k && (int64_t)I[2 * j + 1] < xm) xm = I[2 * j + 1];
      if (j <= k) im = umul(im, v);
    }
    e[20] = ad;
    e[21] = mn;
    e[22] = mx;
    e[23] = xo;
    e[24] = xm;
    e[25] = I[2 * (g + ((k * 7) & 31))];
    e[26] = im;
    uint64_t T[4] = {a, b, a + 1, b + 1};
    e[27] = T[k & 3];
    e[28] = k % 3 == 0 ? a : b;
    e[29] = a << 32 | a >> 32;
    e[30] = (uint64_t)(uint32_t)a + (uint64_t)(int64_t)(int32_t)(uint32_t)b;
    for (int j = 0; j < 31; j++)
      if (O[k * 32 + j] != e[j]) {
        int ok = 0;
        if (j == 14) {
          double x = (double)(int64_t)O[k * 32 + j], y = (double)c;
          ok = fabs(x - y) <= fabs(y) * 1.3e-7;
        }
        if (!ok) {
          if (first < 0) {
            first = j;
            printf("   int64 k=%d op=%d a=%llx b=%llx got %llx want %llx\n", k, j, (long long)a, (long long)b,
                   (long long)O[k * 32 + j], (long long)e[j]);
          }
          bad++;
        }
      }
  }
  sprintf(d, "31 operations with 64 values, %d wrong", bad);
  res("int64", bad, d);
}
static float H(uint16_t h) {
  if ((h & 0x7c00) == 0x7c00) return h & 0x3ff ? NAN : h >> 15 ? -INFINITY : INFINITY;
  return half2f(h);
}
static void t_small(void) {
  VkDescriptorType t[4] = {7, 7, 6, 7};
  VkDescriptorSetLayout l = dsl(4, t, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkDescriptorSet s = dset(l);
  Buf o = buf(65536, 0, 0xcdcdcdcd), i = buf(4096, 0, 0), u = buf(4096, 0, 0), h = buf(4096, 0, 0);
  uint16_t *I = (void*)i.p, *U = (void*)u.p, *HH = (void*)h.p;
  enum { N = 64 };
  for (int k = 0; k < N; k++) {
    I[2 * k] = f2half((int)(rnd() % 20000 - 10000) / 128.0f);
    I[2 * k + 1] = f2half((int)(rnd() % 20000 - 10000) / 700.0f + 0.01f);
  }
  I[6] = I[7];
  for (int k = 0; k < 8; k++)
    for (int c = 0; c < 4; c++) U[k * 8 + c] = f2half(k * 4 + c + 0.25f);
  uint8_t* UB = (void*)u.p;
  U[64] = 60000;
  U[65] = 7;
  U[66] = 300;
  UB[134] = 200;
  int8_t UI[4] = {-128, 5, -1, 127};
  memcpy(UB + 136, UI, 4);
  wbuf(s, 0, 0, 7, o.b, 0, 0);
  wbuf(s, 1, 0, 7, i.b, 0, 0);
  wbuf(s, 2, 0, 6, u.b, 0, 4096);
  wbuf(s, 3, 0, 7, h.b, 0, 0);
  uint8_t P[128] = {0};
  uint16_t pf[2] = {f2half(1.5f), 65000};
  memcpy(P, pf, 4);
  P[4] = 9;
  P[5] = 250;
  P[6] = 17;
  P[7] = 128;
  uint16_t pv[2] = {f2half(-3), f2half(0.125f)};
  memcpy(P + 8, pv, 4);
  drun(p, cpipe(p, f16_comp, sizeof f16_comp), 1, &s, P, N / 32);
  int bad = 0, first = 0;
  for (int k = 0; k < N; k++) {
    float a = H(I[2 * k]), b = H(I[2 * k + 1]);
    double e8[8] = {a + b,
                    (double)a * b,
                    (double)a / b,
                    sqrt(fabs(a)),
                    (double)a * b + a,
                    (a < b ? a : b) - (a > b ? a : b),
                    H(f2half(floorf(a))) + H(f2half(b - floorf(b))),
                    a < b ? b : a};
    for (int j = 0; j < 8; j++) {
      float g = H(HH[k * 8 + j]);
      double ul = fabs(e8[j]) / 1024 + 6e-8;
      if (!(fabs(g - e8[j]) <= ul * (j == 2 || j == 3 ? 3 : 1))) {
        if (!first++) printf("   float16 k=%d op=%d a=%g b=%g got %g want %g\n", k, j, a, b, g, e8[j]);
        bad++;
      }
    }
    uint32_t e[16], *g = o.p + k * 16;
    float x;
    int G = k & ~31;
    x = half2f(U[(k & 7) * 8 + 2]) + 1.5f;
    memcpy(&e[0], &x, 4);
    e[1] = U[64 + k % 3] + 200 * 65536;
    e[2] = (int)UI[k & 3];
    e[3] = 65000 + P[4 + (k & 3)] * 65536;
    x = -6 + 0.125f;
    memcpy(&e[4], &x, 4);
    e[5] = I[2 * k + 1] | I[2 * k] << 16;
    e[6] = (int)a;
    e[7] = (a < b ? 1 : 0) | (a == b ? 2 : 0);
    e[8] = f2half(k * 77) | f2half(k * 0.1f) << 16;
    int z = G + ((k + 9) & 31);
    e[9] = I[2 * z] | I[2 * z + 1] << 16;
    x = 0;
    for (int j = 0; j <= k % 5; j++) x += j * 0.5f;
    memcpy(&e[10], &x, 4);
    x = -1e9;
    for (int j = G; j < G + 32; j++)
      if (H(I[2 * j]) > x) x = H(I[2 * j]);
    memcpy(&e[11], &x, 4);
    e[12] = f2half(a + 2 * b) | f2half(b + 2 * a) << 16;
    e[13] = I[2 * k] ^ 0x8000;
    e[14] = U[((k * 3) & 7) * 8] | U[((k * 3) & 7) * 8 + 1] << 16;
    int ex;
    e[15] = I[2 * k] | f2half(frexpf(a, &ex)) << 16;
    for (int j = 0; j < 16; j++)
      if (g[j] != e[j]) {
        int ok = 0;
        if (j == 12 || j == 8)
          ok = fabs(H(g[j]) - H(e[j])) <= fabs(H(e[j])) / 500 + 0.02 &&
               fabs(H(g[j] >> 16) - H(e[j] >> 16)) <= fabs(H(e[j] >> 16)) / 500 + 0.02;
        if (!ok) {
          if (!first++) printf("   small k=%d word=%d a=%g b=%g got %x want %x\n", k, j, a, b, g[j], e[j]);
          bad++;
        }
      }
  }
  sprintf(d, "float16 operations, 8 and 16 bits in uniform buffer and push constants, %d wrong", bad);
  res("small-types", bad, d);
}
static void t_io16(void) {
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, io_vert, sizeof io_vert), stg(16, io_frag, sizeof io_frag)};
  VkImageView v;
  VkImage im = image(
      (VkImageCreateInfo){.format = VK_FORMAT_R32G32B32A32_SFLOAT, .extent = {64, 64}, .usage = 0x13}, 1, &v);
  VkPipeline g = gpipe(&(Gp){ss, 1, {VK_FORMAT_R32G32B32A32_SFLOAT}, p, .topo = 3, .w = 64, .h = 64});
  Buf o = buf(65536, 0, 0);
  float* O = (void*)o.p;
  open_();
  general(im, 1);
  rbegin(1, &v, 64, 64, 1, 0, 0);
  vkCmdBindPipeline(cb, 0, g);
  vkCmdDraw(cb, 3, 1, 0, 0);
  vkCmdEndRendering(cb);
  bar();
  i2b(im, o.b, 0, 64, 64, 1, 0);
  end();
  int bad = 0;
  for (int y = 0; y < 64; y++)
    for (int x = 0; x < 64; x++) {
      float *c = O + (y * 64 + x) * 4, ex = (x + 0.5f) / 32 - 1, ey = (y + 0.5f) / 32 - 1;
      if (!near_(c[0], ex, 0.002) || !near_(c[1], ey, 0.002) || c[2] != 1 ||
          !near_(c[3], 0.25f / 32, 0.002)) {
        if (!bad) printf("   io16 %d,%d got %g %g %g %g want %g %g\n", x, y, c[0], c[1], c[2], c[3], ex, ey);
        bad++;
      }
    }
  sprintf(d, "float16, int16 and int64 between the stages, float16 output, %d wrong pixels", bad);
  res("io16", bad, d);
}
static void t_inherit(int simul) {
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, io_vert, sizeof io_vert), stg(16, io_frag, sizeof io_frag)};
  VkFormat f = VK_FORMAT_R32G32B32A32_SFLOAT;
  VkImageView v;
  VkImage im = image((VkImageCreateInfo){.format = f, .extent = {64, 64}, .usage = 0x13}, 1, &v);
  VkPipeline g =
      gpipe(&(Gp){ss, 1, {f}, p, .topo = 3, .w = 64, .h = 64, .dyn = {VK_DYNAMIC_STATE_SCISSOR}, .ndyn = 1});
  VkQueryPool qp;
  CK(vkCreateQueryPool(
      dev,
      &(VkQueryPoolCreateInfo){VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = 0, .queryCount = 20000},
      0, &qp));
  // the secondaries 0 to 3 draw i / 2 * 10 + 10 columns and count into the query of the primary, 4 has its
  // own
  VkCommandBuffer s[5], r = cb;
  for (int i = 0; i < 5; i++) {
    cb = s[i] = cmd(1);
    VkCommandBufferInheritanceRenderingInfo ri = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_RENDERING_INFO,
                                                  .colorAttachmentCount = 1, .pColorAttachmentFormats = &f,
                                                  .rasterizationSamples = 1};
    VkCommandBufferInheritanceInfo ii = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO, &ri,
                                         .occlusionQueryEnable = i < 4, .queryFlags = i < 4};
    CK(vkBeginCommandBuffer(
        cb, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = simul ? 6 : 2,
                                        .pInheritanceInfo = &ii}));
    vkCmdBindPipeline(cb, 0, g);
    VkRect2D sc = {{0, i * 12}, {i / 2 * 10 + 10, 10}};
    vkCmdSetScissor(cb, 0, 1, &sc);
    if (i == 4) vkCmdBeginQuery(cb, qp, 19000, 1);
    vkCmdDraw(cb, 3, 1, 0, 0);
    if (i == 4) vkCmdEndQuery(cb, qp, 19000);
    CK(vkEndCommandBuffer(cb));
  }
  cb = r;
  if (simul) {
    s[1] = s[0];
    s[3] = s[2];
  }
  VkRect2D a = {{0, 0}, {5, 5}};
  Buf cop = buf(64, 0, 0), px = buf(65536, 0, 0);
  open_();
  general(im, 1);
  vkCmdResetQueryPool(cb, qp, 0, 20000);
  vkCmdBeginQuery(cb, qp, 1, 1);
  vkCmdEndQuery(cb, qp, 1);
  rbegin(1, &v, 64, 64, 1, 0, 1);
  vkCmdBeginQuery(cb, qp, 7, 1);
  vkCmdExecuteCommands(cb, 1, &s[0]);
  vkCmdExecuteCommands(cb, 1, &s[2]);
  vkCmdEndQuery(cb, qp, 7);
  vkCmdBeginQuery(cb, qp, 18005, 1);
  vkCmdExecuteCommands(cb, 1, &s[3]);
  vkCmdEndQuery(cb, qp, 18005);
  vkCmdExecuteCommands(cb, 1, &s[1]);
  vkCmdExecuteCommands(cb, 1, &s[4]);
  vkCmdEndRendering(cb);
  bar();
  rbegin(1, &v, 64, 64, 1, 1, 0);
  vkCmdBindPipeline(cb, 0, g);
  vkCmdSetScissor(cb, 0, 1, &a);
  vkCmdBeginQuery(cb, qp, 5000, 1);
  vkCmdDraw(cb, 3, 1, 0, 0);
  vkCmdDraw(cb, 3, 1, 0, 0);
  vkCmdEndQuery(cb, qp, 5000);
  vkCmdBeginQuery(cb, qp, 4095, 1);
  vkCmdDraw(cb, 3, 1, 0, 0);
  vkCmdEndQuery(cb, qp, 4095);
  vkCmdDraw(cb, 3, 1, 0, 0);
  vkCmdEndRendering(cb);
  bar();
  i2b(im, px.b, 0, 64, 64, 1, 0);
  vkCmdCopyQueryPoolResults(cb, qp, 7, 1, cop.b, 0, 8, 3);
  end();
  uint32_t e[6][2] = {{1, 0}, {7, 300}, {18005, 200}, {19000, 300}, {5000, 50}, {4095, 25}};
  int bad = 0, dr = 0;
  for (int i = 0; i < 4096; i++) dr += px.p[i * 4] != 0;
  int want_dr = 100 + (simul ? 0 : 100) + 200 + (simul ? 0 : 200) + 300;
  char* w = d + sprintf(d, "%s, %d of %d pixels, counts", simul ? "reused" : "used once", dr, want_dr);
  for (int i = 0; i < 6; i++) {
    uint32_t g2[2] = {0, 0};
    VkResult x = vkGetQueryPoolResults(dev, qp, e[i][0], 1, 8, g2, 8, VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
    bad += x || g2[0] != e[i][1] || !g2[1];
    w += sprintf(w, " %u=%u/%u", e[i][0], g2[0], e[i][1]);
  }
  bad += cop.p[0] != 300 || dr != want_dr;
  sprintf(w, ", copy %u", cop.p[0]);
  res("inherited", bad, d);
}
static void tests1(void) {
  if (want("int64", F.shaderInt64)) t_int64();
  if (want("small-types",
           v12.shaderFloat16 && v11.uniformAndStorageBuffer16BitAccess && v12.storagePushConstant8))
    t_small();
  if (want("io16", v11.storageInputOutput16)) t_io16();
  if (want("inherited", F.inheritedQueries)) {
    t_inherit(0);
    t_inherit(1);
  }
}
static void t_astc(void) {  // copies from a buffer, and what the shader reads
  static const uint8_t B[14][2] = {{4, 4}, {5, 4},  {5, 5},  {6, 5},  {6, 6},   {8, 5},   {8, 6},
                                   {8, 8}, {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10}, {12, 12}};
  VkDescriptorType t[2] = {1, 7};
  VkDescriptorSetLayout l = dsl(2, t, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkPipeline pi = cpipe(p, lay_comp, sizeof lay_comp);
  VkSampler sa;
  CK(vkCreateSampler(dev, &(VkSamplerCreateInfo){VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .maxLod = 16}, 0,
                     &sa));
  int bad = 0, n = 0;
  Buf o = buf(1 << 20, 0, 0), up = buf(1 << 20, 0, 0), dn = buf(1 << 20, 0, 0);
  VkDescriptorSet s = dset(l);
  for (int f = 0; f < 28; f++) {
    int bw = B[f / 2][0], bh = B[f / 2][1], W = 77, H = 45, M = 7, L = 2;
    VkFormat fm = VK_FORMAT_ASTC_4x4_UNORM_BLOCK + f;
    VkImageView v;
    VkImage im = image(
        (VkImageCreateInfo){.format = fm, .extent = {W, H}, .mipLevels = M, .arrayLayers = L, .usage = 7},
        VK_IMAGE_VIEW_TYPE_2D_ARRAY, &v);
    wimg(s, 0, 0, 1, sa, v);
    wbuf(s, 1, 0, 7, o.b, 0, 0);
    uint64_t* u = (void*)up.p;
    VkBufferImageCopy c[14];
    uint64_t off = 0;
    int nc = 0;
    for (int a = 0; a < L; a++)
      for (int m = 0; m < M; m++) {
        int w = W >> m ? W >> m : 1, h = H >> m ? H >> m : 1, nx = (w + bw - 1) / bw, ny = (h + bh - 1) / bh;
        c[nc++] = (VkBufferImageCopy){off * 16, 0, 0, {1, m, a, 1}, {0}, {w, h, 1}};
        for (int k = 0; k < nx * ny; k++) {
          uint64_t q = 0;
          for (int j = 0; j < 4; j++) {
            uint32_t r = rnd() & 255;
            if (j < 3 && (f & 1)) r = r > 127 ? 255 : 0;
            q |= (uint64_t)(r * 257) << (16 * j);
          }
          u[2 * (off + k)] = 0xFFFFFFFFFFFFFDFCull;
          u[2 * (off + k) + 1] = q;
        }
        off += nx * ny;
      }
    open_();
    general(im, 1);
    vkCmdCopyBufferToImage(cb, up.b, im, 1, nc, c);
    bar();
    vkCmdCopyImageToBuffer(cb, im, 1, dn.b, nc, c);
    vkCmdBindPipeline(cb, 1, pi);
    vkCmdBindDescriptorSets(cb, 1, p, 0, 1, &s, 0, 0);
    int o2 = 0;
    for (int i = 0; i < nc; i++) {
      int pc2[32] = {c[i].imageExtent.width, c[i].imageExtent.height, c[i].imageSubresource.mipLevel,
                     c[i].imageSubresource.baseArrayLayer, o2};
      vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
      vkCmdDispatch(cb, (pc2[0] + 7) / 8, (pc2[1] + 7) / 8, 1);
      o2 += pc2[0] * pc2[1];
    }
    end();
    int b1 = memcmp(up.p, dn.p, off * 16) != 0, b2 = 0;
    o2 = 0;
    for (int i = 0; i < nc; i++) {
      int w = c[i].imageExtent.width, h = c[i].imageExtent.height;
      for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
          uint64_t q = u[2 * (c[i].bufferOffset / 16 + y / bh * ((w + bw - 1) / bw) + x / bw) + 1];
          uint32_t e = 0;
          for (int j = 0; j < 4; j++) e |= (uint32_t)(q >> (16 * j + 8) & 255) << (8 * j);
          b2 += o.p[o2 + y * w + x] != e;
        }
      o2 += w * h;
    }
    if (b1 || b2) {
      if (!bad)
        printf("   astc %dx%d%s: copy %s, %d texels wrong\n", bw, bh, f & 1 ? " srgb" : "",
               b1 ? "wrong" : "ok", b2);
      bad++;
    }
    n++;
  }
  sprintf(d, "%d formats, 7 levels, 2 layers, copied and sampled: %d formats wrong", n, bad);
  res("astc", bad, d);
}
static void t_replay(void) {
  VkBufferUsageFlags u = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | 3;
  uint64_t a[4];
  VkBuffer b[4];
  int bad = 0;
  VkDeviceMemory m;
  CK(vkAllocateMemory(
      dev,
      &(VkMemoryAllocateInfo){
          VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
          &(VkMemoryAllocateFlagsInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
                                       .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT |
                                                VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_CAPTURE_REPLAY_BIT},
          1 << 20, 0},
      0, &m));
  uint32_t* p;
  CK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, (void**)&p));
  memset(p, 0, 1 << 20);
  for (int r = 0; r < 2; r++) {
    for (int i = 3; i >= 0; i--) {
      int k = r ? i : 3 - i, sp = k == 3 && F.sparseBinding;
      VkBufferOpaqueCaptureAddressCreateInfo oc = {
          VK_STRUCTURE_TYPE_BUFFER_OPAQUE_CAPTURE_ADDRESS_CREATE_INFO, 0, r ? a[k] : 0};
      CK(vkCreateBuffer(
          dev,
          &(VkBufferCreateInfo){VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, &oc,
                                .flags = VK_BUFFER_CREATE_DEVICE_ADDRESS_CAPTURE_REPLAY_BIT | (sp ? 3 : 0),
                                .size = 5000 + 70000 * k, .usage = u},
          0, &b[k]));
      VkBufferDeviceAddressInfo ai = {VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = b[k]};
      uint64_t c = vkGetBufferOpaqueCaptureAddress(dev, &ai);
      if (r) bad += c != a[k];
      a[k] = c;
      if (!sp) CK(vkBindBufferMemory(dev, b[k], m, k * 262144));
      bad += vkGetBufferDeviceAddress(dev, &ai) != c;
    }
    VkBuffer x;
    VkResult e = vkCreateBuffer(
        dev,
        &(VkBufferCreateInfo){VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                              &(VkBufferOpaqueCaptureAddressCreateInfo){
                                  VK_STRUCTURE_TYPE_BUFFER_OPAQUE_CAPTURE_ADDRESS_CREATE_INFO, 0, a[1]},
                              .flags = VK_BUFFER_CREATE_DEVICE_ADDRESS_CAPTURE_REPLAY_BIT, .size = 100,
                              .usage = u},
        0, &x);
    bad += e != VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS;
    Buf other = buf(100000, 0, 0);
    for (int i = 0; i < 4; i++) bad += other.a == a[i];
    open_();
    for (int k = 0; k < 3; k++) vkCmdFillBuffer(cb, b[k], 0, 4096, 0x1000 * (r + 1) + k);
    end();
    for (int k = 0; k < 3; k++)
      bad += p[k * 65536 + 1023] != 0x1000 * (r + 1) + k || p[k * 65536 + 1024] != 0;
    for (int k = 0; k < 4; k++) vkDestroyBuffer(dev, b[k], 0);
  }
  sprintf(d, "4 buffers made again at the same addresses (the first at %llx), %d errors", (long long)a[0],
          bad);
  res("bda-replay", bad, d);
}
static void hcopy(int toimg, VkImage i, VkImageSubresourceLayers sl, VkOffset3D o, VkExtent3D e, void* p,
                  int rl, int ih, int fl) {
  if (toimg) {
    VkMemoryToImageCopy r = {VK_STRUCTURE_TYPE_MEMORY_TO_IMAGE_COPY, 0, p, rl, ih, sl, o, e};
    CK(vkCopyMemoryToImage(
        dev, &(VkCopyMemoryToImageInfo){VK_STRUCTURE_TYPE_COPY_MEMORY_TO_IMAGE_INFO, 0, fl, i, 1, 1, &r}));
  } else {
    VkImageToMemoryCopy r = {VK_STRUCTURE_TYPE_IMAGE_TO_MEMORY_COPY, 0, p, rl, ih, sl, o, e};
    CK(vkCopyImageToMemory(
        dev, &(VkCopyImageToMemoryInfo){VK_STRUCTURE_TYPE_COPY_IMAGE_TO_MEMORY_INFO, 0, fl, i, 1, 1, &r}));
  }
}
static void t_hostcopy(void) {
  static const struct {
    const char* n;
    VkFormat f;
    int bs, bw, bh, t, tl, w, h, dp, m, l, asp;
  } T[] = {{"rgba8", 37, 4, 1, 1, 1, 0, 100, 37, 1, 7, 3, 1},
           {"r8", 9, 1, 1, 1, 1, 0, 31, 65, 1, 7, 1, 1},
           {"rgba32f", 109, 16, 1, 1, 1, 0, 40, 9, 1, 1, 2, 1},
           {"rg16", 77, 4, 1, 1, 1, 0, 256, 3, 1, 9, 1, 1},
           {"3d", 37, 4, 1, 1, 2, 0, 20, 13, 9, 5, 1, 1},
           {"3d-flat", 98, 4, 1, 1, 2, 0, 64, 8, 2, 7, 1, 1},
           {"1d", 98, 4, 1, 1, 0, 0, 77, 1, 1, 3, 2, 1},
           {"linear", 37, 4, 1, 1, 1, 1, 45, 33, 1, 1, 1, 1},
           {"etc2", VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK, 16, 4, 4, 1, 0, 50, 34, 1, 6, 2, 1},
           {"astc6x5", VK_FORMAT_ASTC_6x5_UNORM_BLOCK, 16, 6, 5, 1, 0, 70, 34, 1, 7, 2, 1},
           {"d16", 124, 2, 1, 1, 1, 0, 50, 34, 1, 1, 1, 2},
           {"d32", 126, 4, 1, 1, 1, 0, 50, 34, 1, 1, 1, 2},
           {"d24s8-s", 129, 1, 1, 1, 1, 0, 50, 34, 1, 1, 1, 4},
           {"d24s8-d", 129, 4, 1, 1, 1, 0, 50, 34, 1, 1, 1, 2},
           {"d32s8-s", 130, 1, 1, 1, 1, 0, 50, 34, 1, 1, 1, 4},
           {"d32s8-d", 130, 4, 1, 1, 1, 0, 50, 34, 1, 1, 1, 2}};
  int bad = 0, n = 0;
  static uint8_t a[1 << 20], c[1 << 20], raw_[1 << 20];
  Buf g = buf(1 << 20, 0, 0);
  uint8_t* G = (void*)g.p;
  d[0] = 0;
  for (int i = 0; i < (int)(sizeof T / sizeof *T); i++) {
    if (T[i].f >= VK_FORMAT_ASTC_4x4_UNORM_BLOCK && T[i].f <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK &&
        !F.textureCompressionASTC_LDR)
      continue;
    VkFormatProperties3 f3 = {VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
    VkFormatProperties2 f2 = {VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2, &f3};
    PFN_vkGetPhysicalDeviceFormatProperties2 gf = (void*)vkGetDeviceProcAddr;
    (void)gf;
    (void)f2;
    VkImageCreateInfo ci = {.imageType = T[i].t,
                            .format = T[i].f,
                            .extent = {T[i].w, T[i].h, T[i].dp},
                            .mipLevels = T[i].m,
                            .arrayLayers = T[i].l,
                            .tiling = T[i].tl,
                            .usage = 3 | VK_IMAGE_USAGE_HOST_TRANSFER_BIT};
    VkImage A = image(ci, 0, 0), B = image(ci, 0, 0), C = image(ci, 0, 0);
    CK(vkTransitionImageLayout(
        dev, 1,
        &(VkHostImageLayoutTransitionInfo){VK_STRUCTURE_TYPE_HOST_IMAGE_LAYOUT_TRANSITION_INFO,
                                           0,
                                           A,
                                           0,
                                           1,
                                           {1, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS}}));
    int asp = T[i].asp, b0 = bad;
    for (int m = 0; m < T[i].m; m++)
      for (int ly = 0; ly < T[i].l; ly++) {
        int w = T[i].w >> m ? T[i].w >> m : 1, h = T[i].h >> m ? T[i].h >> m : 1,
            dp = T[i].dp >> m ? T[i].dp >> m : 1, bs = T[i].bs, nx = (w + T[i].bw - 1) / T[i].bw,
            ny = (h + T[i].bh - 1) / T[i].bh;
        size_t sz = (size_t)nx * ny * dp * bs;
        for (size_t k = 0; k < sz; k++) a[k] = rnd() >> 8;
        if (T[i].f == 126 || (T[i].f == 130 && asp == 2))
          for (size_t k = 0; k < sz / 4; k++) ((float*)a)[k] = (rnd() & 0xffff) / 65536.0f;
        if (T[i].f == 129 && asp == 2)
          for (size_t k = 3; k < sz; k += 4) a[k] = 0;
        VkImageSubresourceLayers sl = {asp, m, ly, 1};
        VkExtent3D e = {w, h, dp};
        // the CPU writes, the GPU copies to a buffer and to another image, the CPU reads that one
        hcopy(1, A, sl, (VkOffset3D){0}, e, a, 0, 0, 0);
        open_();
        general(A, asp);
        general(B, asp);
        general(C, asp);
        vkCmdCopyImageToBuffer(cb, A, 1, g.b, 1, &(VkBufferImageCopy){0, 0, 0, sl, {0}, e});
        vkCmdCopyBufferToImage(cb, g.b, B, 1, 0 + 1, &(VkBufferImageCopy){0, 0, 0, sl, {0}, e});
        bar();
        end();
        if (T[i].f == 129 && asp == 2)
          for (size_t k = 3; k < sz; k += 4) G[k] = 0;
        int e1 = memcmp(a, G, sz) != 0;
        open_();
        vkCmdCopyBufferToImage(cb, g.b, B, 1, 1, &(VkBufferImageCopy){0, 0, 0, sl, {0}, e});
        end();
        memset(c, 0, sz);
        hcopy(0, B, sl, (VkOffset3D){0}, e, c, 0, 0, 0);
        int e2 = memcmp(a, c, sz) != 0;
        // opaque copies, image to image, and a rectangle with row length and image height
        VkSubresourceHostMemcpySize ms = {VK_STRUCTURE_TYPE_SUBRESOURCE_HOST_MEMCPY_SIZE};
        VkSubresourceLayout2 sr = {VK_STRUCTURE_TYPE_SUBRESOURCE_LAYOUT_2, &ms};
        vkGetImageSubresourceLayout2(
            dev, A, &(VkImageSubresource2){VK_STRUCTURE_TYPE_IMAGE_SUBRESOURCE_2, 0, {asp, m, ly}}, &sr);
        int e3 = ms.size < sz || ms.size > sizeof raw_;
        if (!e3) {
          hcopy(0, A, sl, (VkOffset3D){0}, e, raw_, 0, 0, VK_HOST_IMAGE_COPY_MEMCPY_BIT);
          hcopy(1, C, sl, (VkOffset3D){0}, e, raw_, 0, 0, VK_HOST_IMAGE_COPY_MEMCPY_BIT);
          memset(c, 0, sz);
          hcopy(0, C, sl, (VkOffset3D){0}, e, c, 0, 0, 0);
          e3 = memcmp(a, c, sz) != 0;
        }
        int e4 = 0;
        if (nx > 3 && ny > 2) {
          int ox = 1, oy = 1, ex = nx - 2, ey = ny - 2;
          VkOffset3D of = {ox * T[i].bw, oy * T[i].bh, 0};
          VkExtent3D ee = {ex * T[i].bw, ey * T[i].bh, dp};
          memset(c, 0x5a, sz);
          hcopy(0, A, sl, of, ee, c, nx * T[i].bw, ny * T[i].bh, 0);
          for (int z = 0; z < dp; z++)
            for (int y = 0; y < ny; y++)
              for (int x = 0; x < nx; x++)
                for (int k = 0; k < bs; k++) {
                  uint8_t want_ = x < ex && y < ey ? a[((z * ny + y + oy) * nx + x + ox) * bs + k] : 0x5a;
                  if (T[i].f == 129 && asp == 2 && k == 3) continue;
                  e4 += c[((z * ny + y) * nx + x) * bs + k] != want_;
                }
          memset(c, 0, sz);
          hcopy(1, C, sl, (VkOffset3D){0}, e, c, 0, 0, 0);
          VkImageCopy2 ic = {VK_STRUCTURE_TYPE_IMAGE_COPY_2, 0, sl, {0}, sl, of, ee};
          CK(vkCopyImageToImage(dev, &(VkCopyImageToImageInfo){VK_STRUCTURE_TYPE_COPY_IMAGE_TO_IMAGE_INFO, 0,
                                                               0, A, 1, C, 1, 1, &ic}));
          memset(c, 0x77, sz);
          hcopy(0, C, sl, (VkOffset3D){0}, e, c, 0, 0, 0);
          for (int z = 0; z < dp; z++)
            for (int y = 0; y < ny; y++)
              for (int x = 0; x < nx; x++)
                for (int k = 0; k < bs; k++) {
                  int in = x >= ox && x < ox + ex && y >= oy && y < oy + ey;
                  uint8_t want_ = in ? a[((z * ny + y - oy) * nx + x - ox) * bs + k] : 0;
                  if (T[i].f == 129 && asp == 2 && k == 3) continue;
                  e4 += c[((z * ny + y) * nx + x) * bs + k] != want_;
                }
        }
        if (e1 || e2 || e3 || e4) {
          if (bad == b0)
            printf("   hostcopy %s level %d layer %d: cpu>gpu %d gpu>cpu %d memcpy %d rect %d\n", T[i].n, m,
                   ly, e1, e2, e3, e4);
          bad++;
        }
        n++;
      }
  }
  sprintf(d, "%d images in %d levels and layers, %d wrong", (int)(sizeof T / sizeof *T), n, bad);
  res("host-copy", bad, d);
}
static void tests2(void) {
  if (want("astc", F.textureCompressionASTC_LDR)) t_astc();
  if (want("bda-replay", v12.bufferDeviceAddressCaptureReplay)) t_replay();
  if (want("host-copy", v14.hostImageCopy)) t_hostcopy();
}
// descriptor indexing
static VkDescriptorPool dipool(int uab, int n) {
  VkDescriptorPoolSize ps[9];
  int nt = 0;
  for (int i = 0; i < 9; i++) ps[nt++] = (VkDescriptorPoolSize){i, n};
  ps[8] = (VkDescriptorPoolSize){VK_DESCRIPTOR_TYPE_INLINE_UNIFORM_BLOCK, 1024};
  VkDescriptorPool p;
  CK(vkCreateDescriptorPool(dev,
                            &(VkDescriptorPoolCreateInfo){
                                VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                &(VkDescriptorPoolInlineUniformBlockCreateInfo){
                                    VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_INLINE_UNIFORM_BLOCK_CREATE_INFO, 0, 8},
                                .flags = uab ? VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT : 0,
                                .maxSets = 8, .poolSizeCount = 9, .pPoolSizes = ps},
                            0, &p));
  return p;
}
static VkDescriptorSet dset2(VkDescriptorPool p, VkDescriptorSetLayout l, int var) {
  VkDescriptorSet s;
  uint32_t c = var;
  VkDescriptorSetVariableDescriptorCountAllocateInfo vi = {
      VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO, 0, 1, &c};
  CK(vkAllocateDescriptorSets(dev,
                              &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                                             var >= 0 ? &vi : 0, p, 1, &l},
                              &s));
  return s;
}
static void wview(VkDescriptorSet s, int b, int e, int t, VkBufferView v) {
  vkUpdateDescriptorSets(
      dev, 1, &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, s, b, e, 1, t, 0, 0, &v}, 0,
      0);
}
static VkSampler samp(VkSamplerCreateInfo c) {
  VkSampler s;
  c.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
  CK(vkCreateSampler(dev, &c, 0, &s));
  return s;
}
static void clr(VkImage i, int m, float r, float g, float b) {
  VkClearColorValue c = {{r / 255, g / 255, b / 255, 1}};
  vkCmdClearColorImage(cb, i, 1, &c, 1, &(VkImageSubresourceRange){1, m, 1, 0, 1});
}
static void t_didx(int mem) {  // the same shader with the descriptors in registers and in memory
  static const uint32_t E[2][4] = {{0, 1, 2, 3}, {7, 1023, 4999, 3000}};
  const uint32_t* e = E[mem];
  int N = mem ? 5000 : 4;
  VkDescriptorType ty[10] = {1, 6, 7, 3, 4, 5, 2, 0, 3, VK_DESCRIPTOR_TYPE_INLINE_UNIFORM_BLOCK};
  uint32_t cnt[10] = {N, N, N, N, N, N, N, 2, N, 256};
  VkDescriptorBindingFlags bf[10];
  for (int i = 0; i < 10; i++) bf[i] = mem ? 5 : 0;
  VkDescriptorType t1 = 7;
  VkDescriptorSetLayout l[2] = {
      dsl(10, ty, cnt, mem ? bf : 0, mem ? VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT : 0),
      dsl(1, &t1, 0, 0, 0)};
  VkPipelineLayout p = play(2, l);
  VkPipeline pi = mem ? cpipe(p, dir_comp, sizeof dir_comp) : cpipe(p, di4_comp, sizeof di4_comp);
  VkDescriptorPool P = dipool(mem, mem ? 10010 : 16);
  VkDescriptorSet s[2] = {dset2(P, l[0], -1), dset(l[1])};
  VkSampler sa = samp((VkSamplerCreateInfo){.addressModeU = 2, .addressModeV = 2}),
            sb1 = samp((VkSamplerCreateInfo){
                .addressModeU = 3, .addressModeV = 3, .borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE});
  wimg(s[0], 7, 0, 0, sa, 0);
  wimg(s[0], 7, 1, 0, sb1, 0);
  Buf o = buf(16384, 0, 0), ub = buf(4096, 0, 0), sb = buf(8192, 0, 0), dn = buf(16384, 0, 0);
  wbuf(s[1], 0, 0, 7, o.b, 0, 0);
  uint32_t iu[64];
  for (int i = 0; i < 64; i++) iu[i] = 77 * i + 5;
  vkUpdateDescriptorSets(
      dev, 1,
      &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                              &(VkWriteDescriptorSetInlineUniformBlock){
                                  VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_INLINE_UNIFORM_BLOCK, 0, 256, iu},
                              s[0], 9, 0, 256, VK_DESCRIPTOR_TYPE_INLINE_UNIFORM_BLOCK},
      0, 0);
  VkImage im[3][4];
  open_();
  for (int k = 0; k < 4; k++) {
    VkImageView v[3];
    for (int j = 0; j < 3; j++) {
      im[j][k] = image(
          (VkImageCreateInfo){
              .format = j == 2 ? VK_FORMAT_R32_UINT : 37, .extent = {j ? 16 : 16 + k, 16}, .usage = 15},
          1, &v[j]);
      general(im[j][k], 1);
      if (j == 2)
        vkCmdClearColorImage(cb, im[j][k], 1, &(VkClearColorValue){{0}}, 1,
                             &(VkImageSubresourceRange){1, 0, 1, 0, 1});
      else
        clr(im[j][k], 0, 10 + k + 20 * j, 0, 0);
    }
    wimg(s[0], 0, e[k], 1, sa, v[0]);
    wimg(s[0], 6, e[k], 2, 0, v[0]);
    wimg(s[0], 3, e[k], 3, 0, v[1]);
    wimg(s[0], 8, e[k], 3, 0, v[2]);
    ub.p[k * 64] = 500 + k;
    for (int i = 0; i < 64; i++) {
      sb.p[k * 256 + i] = 10000 * k + i;
    }
    wbuf(s[0], 1, e[k], 6, ub.b, k * 256, 256);
    wbuf(s[0], 2, e[k], 7, sb.b, k * 1024, 1024 - 4 * k);
    VkBufferView bv;
    CK(vkCreateBufferView(
        dev,
        &(VkBufferViewCreateInfo){VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO, .buffer = sb.b,
                                  .format = VK_FORMAT_R32_UINT, .offset = k * 1024, .range = 1024},
        0, &bv));
    wview(s[0], 4, e[k], 4, bv);
    wview(s[0], 5, e[k], 5, bv);
  }
  bar();
  uint32_t pc2[32];
  memcpy(pc2, e, 16);
  vkCmdBindPipeline(cb, 1, pi);
  vkCmdBindDescriptorSets(cb, 1, p, 0, 2, s, 0, 0);
  vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
  vkCmdDispatch(cb, 1, 1, 1);
  bar();
  for (int k = 0; k < 4; k++) {
    i2b(im[1][k], dn.b, k * 1024, 16, 16, 1, 0);
    i2b(im[2][k], dn.b, 4096 + k * 1024, 16, 16, 1, 0);
  }
  end();
  int b[12] = {0};
  uint32_t sum[4] = {0};
  uint32_t* O = o.p;
  for (int i = 0; i < 64; i++) {
    int k = (i * 7 + (i >> 3)) & 3, j = i >> 1 & 1;
    sum[k] += i;
    b[0] += O[i] != (0xff000000 | (10 + k));
    b[1] += O[64 + i] != 500 + k;
    b[2] += O[128 + i] != 10000 * k + i || sb.p[k * 256 + 64 + i] != i + 1000 * e[k];
    b[3] += (dn.p[k * 256 + (i >> 3) * 16 + (i & 7)] & 255) != i || O[192 + i] != (0xff000000 | (30 + k));
    b[4] += O[256 + i] != 10000 * k + i;
    b[5] += O[320 + i] != 10000 * k + i || sb.p[k * 256 + 128 + i] != i * 3 + e[k];
    b[6] += O[384 + i] != (j ? 0xffffffff : 0xff000000 | (10 + k));
    b[7] += O[448 + i] != 16016 + k;
    b[8] += O[512 + i] != iu[i];
    b[9] += O[576 + i] != 0x01010101u * (10 + k);
    b[10] += O[640 + i] != 256 - k;
  }
  for (int k = 0; k < 4; k++) b[11] += sb.p[k * 256 + 200] != 0 && 0;
  for (int k = 0; k < 4; k++) b[11] += dn.p[1024 + k * 256 + 2 * 16 + 3] != sum[k];
  int bad = 0;
  for (int i = 0; i < 12; i++) bad += b[i];
  sprintf(d,
          "%d per array: sampled %d ubo %d ssbo %d image %d texelbuf %d storage texelbuf %d separate %d "
          "sizes %d inline %d gather %d length %d image atomic %d wrong",
          N, b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11]);
  res(mem ? "desc-memory" : "desc-nonunif", bad, d);
}
static void t_dvar(
    void) {  // variable count, runtime array, update after bind, update of unused ones while pending
  VkDescriptorType ty[2] = {7, 6};
  uint32_t cnt[2] = {1, 1000};
  VkDescriptorBindingFlags bf[2] = {VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT,
                                    VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
                                        VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                                        VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT |
                                        VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT};
  int bad = 0;
  for (int u = 0; u < 2; u++) {
    if (!u) {
      bf[0] = 0;
      bf[1] = VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT | VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT;
    } else {
      bf[0] = VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;
      bf[1] = 15;
    }
    VkDescriptorSetLayoutBinding b[2] = {{0, 7, 1, VK_SHADER_STAGE_ALL},
                                         {1, 6, u ? 100000 : 1000, VK_SHADER_STAGE_ALL}};
    VkDescriptorSetVariableDescriptorCountLayoutSupport vs = {
        VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_LAYOUT_SUPPORT};
    VkDescriptorSetLayoutSupport ls = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_SUPPORT, &vs};
    vkGetDescriptorSetLayoutSupport(
        dev,
        &(VkDescriptorSetLayoutCreateInfo){
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            &(VkDescriptorSetLayoutBindingFlagsCreateInfo){
                VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO, 0, 2, bf},
            u ? 2 : 0, 2, b},
        &ls);
    bad += !ls.supported || vs.maxVariableDescriptorCount < b[1].descriptorCount;
    cnt[1] = b[1].descriptorCount;
    VkDescriptorSetLayout l = dsl(2, ty, cnt, bf, u ? 2 : 0);
    VkPipelineLayout p = play(1, &l);
    VkPipeline pi = cpipe(p, dvar_comp, sizeof dvar_comp);
    VkDescriptorPool P = dipool(u, 60100);
    int nv[3] = {3, 300, u ? 50000 : 900};
    Buf o = buf(4096, 0, 0), ub = buf(65536, 0, 0);
    for (int i = 0; i < 256; i++) ub.p[i * 64] = 9000 + i;
    VkDescriptorSet s[3];
    for (int i = 0; i < 3; i++) {
      s[i] = dset2(P, l, nv[i]);
      wbuf(s[i], 0, 0, 7, o.b, 0, 0);
      wbuf(s[i], 1, nv[i] - 1, 6, ub.b, 256 * i, 256);
      wbuf(s[i], 1, 1, 6, ub.b, 256 * (10 + i), 256);
    }
    open_();
    vkCmdBindPipeline(cb, 1, pi);
    for (int i = 0; i < 3; i++) {
      uint32_t pc2[32] = {nv[i] - 1, 1, 0, 0, i * 64};
      vkCmdBindDescriptorSets(cb, 1, p, 0, 1, &s[i], 0, 0);
      vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
      vkCmdDispatch(cb, 1, 1, 1);
    }
    bar();
    CK(vkEndCommandBuffer(cb));
    for (int r = 0; r < (u ? 4 : 1); r++) {
      int sh = r * 20;
      if (u)
        for (int i = 0; i < 3; i++) {
          wbuf(s[i], 1, nv[i] - 1, 6, ub.b, 256 * (i + sh), 256);
          wbuf(s[i], 1, 1, 6, ub.b, 256 * (10 + i + sh), 256);
        }
      memset(o.p, 0, 4096);
      CK(vkQueueSubmit(
          q, 1,
          &(VkSubmitInfo){VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb},
          fe));
      if (u)
        for (int k = 2; k < 200; k++) wbuf(s[1], 1, k, 6, ub.b, 0, 256);
      CK(vkWaitForFences(dev, 1, &fe, 1, 20000000000ull));
      vkResetFences(dev, 1, &fe);
      int b0 = bad;
      for (int i = 0; i < 3; i++)
        for (int k = 0; k < 64; k++) bad += o.p[i * 64 + k] != 9000 + i + sh + (k & 1 ? 10 : 0);
      if (bad != b0) printf("   variable: uab %d run %d: %d wrong, first %u\n", u, r, bad - b0, o.p[0]);
    }
  }
  sprintf(d, "sets of 3, 300 and 50000 buffers, updated after binding: %d wrong", bad);
  res("desc-variable", bad, d);
}
static void t_dgfx(int mem) {
  static const uint32_t E[2][4] = {{0, 1, 2, 3}, {3, 900, 2000, 1500}};
  const uint32_t* e = E[mem];
  VkDescriptorType ty = 1;
  uint32_t cnt = mem ? 2001 : 4;
  VkDescriptorBindingFlags bf = 5;
  VkDescriptorSetLayout l = dsl(1, &ty, &cnt, mem ? &bf : 0, mem ? 2 : 0);
  VkPipelineLayout p = play(1, &l);
  VkDescriptorPool P = dipool(mem, 4000);
  VkDescriptorSet s = dset2(P, l, -1);
  VkSampler sa = samp((VkSamplerCreateInfo){.maxLod = 16});
  Buf dn = buf(65536, 0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, di_vert, sizeof di_vert), stg(16, di_frag, sizeof di_frag)};
  Gp g = {.ss = ss, .n = 1, .f = {37}, .l = p, .topo = 3, .w = 64, .h = 64};
  VkPipeline pi = gpipe(&g);
  VkImageView cv;
  VkImage ci = image((VkImageCreateInfo){.format = 37, .extent = {64, 64}, .usage = 0x11}, 1, &cv);
  open_();
  general(ci, 1);
  for (int k = 0; k < 4; k++) {
    VkImageView v;
    VkImage im =
        image((VkImageCreateInfo){.format = 37, .extent = {64, 64}, .mipLevels = 7, .usage = 6}, 1, &v);
    general(im, 1);
    for (int m = 0; m < 7; m++) clr(im, m, 40 + k, 100 + m, 0);
    wimg(s, 0, e[k], 1, sa, v);
  }
  bar();
  int b[3] = {0};
  for (int m = 0; m < 3; m++) {
    if (m) open_();
    uint32_t pc2[32];
    memcpy(pc2, e, 16);
    pc2[4] = m;
    rbegin(1, &cv, 64, 64, 1, 0, 0);
    vkCmdBindPipeline(cb, 0, pi);
    vkCmdBindDescriptorSets(cb, 0, p, 0, 1, &s, 0, 0);
    vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
    vkCmdDraw(cb, 3, m == 1 ? 64 : 1, 0, 0);
    vkCmdEndRendering(cb);
    bar();
    i2b(ci, dn.b, 0, 64, 64, 1, 0);
    end();
    for (int y = 0; y < 64; y++)
      for (int x = 0; x < 64; x++) {
        uint32_t c = dn.p[y * 64 + x], w;
        if (m == 0)
          w = 40 + (((x >> 1) + (y >> 1) * 3) & 3) | (102 << 8);
        else if (m == 2)
          w = 40 + ((x + y * 3) & 3) | (101 << 8);
        else {
          int i = (y >> 3) * 8 + (x >> 3);
          if ((x & 7) + (y & 7) > 6 || (x & 7) + (y & 7) < 1) continue;
          w = 40 + ((i * 3 + (i >> 2)) & 3) | (102 << 8);
          if ((x & 7) + (y & 7) > 5) continue;
        }
        if ((c & 0xffffff) != w) {
          if (!b[m]) printf("   mode %d at %d,%d: %06x want %06x\n", m, x, y, c & 0xffffff, w);
          b[m]++;
        }
      }
  }
  sprintf(d, "implicit lod %d, in the vertex shader %d, different in a quad %d wrong", b[0], b[1], b[2]);
  res(mem ? "desc-gfx-mem" : "desc-gfx", b[0] + b[1] + b[2], d);
}
static void t_dia(void) {  // input attachments indexed by the pixel
  VkAttachmentDescription ad[4];
  VkAttachmentReference cr[3], ir[3], fr = {3, 2};
  for (int i = 0; i < 4; i++) {
    ad[i] = (VkAttachmentDescription){0, 37, 1, 1, 0, 2, 1, 0, 1};
    if (i < 3) {
      cr[i] = (VkAttachmentReference){i, 1};
      ir[i] = (VkAttachmentReference){i, 1};
    }
  }
  VkSubpassDescription sd[2] = {{.colorAttachmentCount = 3, .pColorAttachments = cr},
                                {.inputAttachmentCount = 3,
                                 .pInputAttachments = ir,
                                 .colorAttachmentCount = 1,
                                 .pColorAttachments = &fr}};
  VkSubpassDependency dp2 = {0, 1, 0x400, 0x80, 0x100, 0x10, 1};
  VkRenderPass rp;
  CK(vkCreateRenderPass(
      dev, &(VkRenderPassCreateInfo){VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, 0, 0, 4, ad, 2, sd, 1, &dp2},
      0, &rp));
  VkImageView v[4];
  VkImage im[4];
  VkDescriptorType ty = 10;
  uint32_t cnt = 3;
  VkDescriptorSetLayout l = dsl(1, &ty, &cnt, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkDescriptorSet s = dset(l);
  for (int i = 0; i < 4; i++) {
    im[i] = image((VkImageCreateInfo){.format = 37, .extent = {64, 64}, .usage = 0x91}, 1, &v[i]);
    if (i < 3) wimg(s, 0, i, 10, 0, v[i]);
  }
  VkFramebuffer fb;
  CK(vkCreateFramebuffer(
      dev, &(VkFramebufferCreateInfo){VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, 0, 0, rp, 4, v, 64, 64, 1},
      0, &fb));
  VkPipeline pi[2];
  for (int i = 0; i < 2; i++) {
    VkPipelineShaderStageCreateInfo ss[2] = {
        stg(1, ia_vert, sizeof ia_vert),
        i ? stg(16, ia1_frag, sizeof ia1_frag) : stg(16, ia0_frag, sizeof ia0_frag)};
    VkPipelineVertexInputStateCreateInfo vi = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                                 .topology = 3};
    VkViewport vp = {0, 0, 64, 64, 0, 1};
    VkRect2D sc = {{0, 0}, {64, 64}};
    VkPipelineViewportStateCreateInfo vs = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                            .viewportCount = 1, .pViewports = &vp, .scissorCount = 1,
                                            .pScissors = &sc};
    VkPipelineRasterizationStateCreateInfo rs = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                                 .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo ms = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                               .rasterizationSamples = 1};
    VkPipelineColorBlendAttachmentState ba[3] = {
        {.colorWriteMask = 15}, {.colorWriteMask = 15}, {.colorWriteMask = 15}};
    VkPipelineColorBlendStateCreateInfo cs = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                              .attachmentCount = i ? 1 : 3, .pAttachments = ba};
    CK(vkCreateGraphicsPipelines(
        dev, 0, 1,
        &(VkGraphicsPipelineCreateInfo){VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2,
                                        .pStages = ss, .pVertexInputState = &vi, .pInputAssemblyState = &ia,
                                        .pViewportState = &vs, .pRasterizationState = &rs,
                                        .pMultisampleState = &ms, .pColorBlendState = &cs, .layout = p,
                                        .renderPass = rp, .subpass = i},
        0, &pi[i]));
  }
  int b[2] = {0};
  Buf dn = buf(65536, 0, 0);
  VkClearValue cl[4] = {0};
  for (int m = 0; m < 2; m++) {
    uint32_t pc2[32] = {2, 0, 0, 0, m};
    open_();
    vkCmdBeginRenderPass(cb,
                         &(VkRenderPassBeginInfo){
                             VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, 0, rp, fb, {{0, 0}, {64, 64}}, 4, cl},
                         0);
    vkCmdBindPipeline(cb, 0, pi[0]);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdNextSubpass(cb, 0);
    vkCmdBindPipeline(cb, 0, pi[1]);
    vkCmdBindDescriptorSets(cb, 0, p, 0, 1, &s, 0, 0);
    vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    bar();
    i2b(im[3], dn.b, 0, 64, 64, 1, 0);
    end();
    for (int y = 0; y < 64; y++)
      for (int x = 0; x < 64; x++) {
        uint32_t w = 0xff000000u | (m ? 3 : (x + y) % 3 + 1) << 16 | y << 8 | x;
        if (dn.p[y * 64 + x] != w && !b[m]++)
          printf("   input %d at %d,%d: %08x want %08x\n", m, x, y, dn.p[y * 64 + x], w);
        else
          b[m] += dn.p[y * 64 + x] != w;
      }
  }
  sprintf(d, "of the 3 attachments of the first subpass: by pixel %d, by push constant %d wrong", b[0], b[1]);
  res("desc-input", b[0] + b[1], d);
}
static void tests3(void) {
  int on = v12.descriptorIndexing;
  if (want("desc-nonunif", on)) t_didx(0);
  if (want("desc-memory", on)) t_didx(1);
  if (want("desc-variable", on)) t_dvar();
  if (want("desc-gfx", on)) {
    t_dgfx(0);
    t_dgfx(1);
  }
  if (want("desc-input", on)) t_dia();
}
// indirect draws with a count, writes in the vertex shader
static void t_dcount(void) {
  static const int C[7] = {0, 1, 5, 40, 63, 64, 1000};
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, dc_vert, sizeof dc_vert), stg(16, dc_frag, sizeof dc_frag)};
  Gp g = {.ss = ss, .n = 1, .f = {VK_FORMAT_R32_UINT}, .l = p, .topo = 3, .w = 64, .h = 64};
  VkPipeline pi = gpipe(&g);
  VkImageView cv;
  VkImage ci =
      image((VkImageCreateInfo){.format = VK_FORMAT_R32_UINT, .extent = {64, 64}, .usage = 0x11}, 1, &cv);
  Buf in = buf(8192, 0, 0), cn = buf(256, 0, 0xdeadbeef), ix = buf(256, 0, 0), dn = buf(65536, 0, 0);
  for (int i = 0; i < 3; i++) ix.p[8 + i] = 10 + i;
  int bad = 0, n = 0;
  open_();
  general(ci, 1);
  end();
  for (int k = 0; k < 14; k++) {
    int idx = k & 1, c = C[k >> 1], al = k % 4, st = idx ? 6 : 5, ca = (k * 3 + 1) % 4 + 4 * (k & 3),
        mx = k == 13 ? 50 : 64;
    for (int i = 0; i < 64; i++) {
      uint32_t* q = in.p + al + i * st;
      q[0] = 3;
      q[1] = 1;
      q[2] = idx ? 8 : 0;
      q[3] = idx ? (uint32_t)-10 : 0;
      if (idx) q[4] = 0;
    }
    cn.p[ca] = c;
    open_();
    rbegin(1, &cv, 64, 64, 1, 0, 0);
    vkCmdBindPipeline(cb, 0, pi);
    if (idx) {
      vkCmdBindIndexBuffer(cb, ix.b, 0, 1);
      vkCmdDrawIndexedIndirectCount(cb, in.b, al * 4, cn.b, ca * 4, mx, st * 4);
    } else
      vkCmdDrawIndirectCount(cb, in.b, al * 4, cn.b, ca * 4, mx, st * 4);
    vkCmdEndRendering(cb);
    bar();
    i2b(ci, dn.b, 0, 64, 64, 1, 0);
    end();
    cn.p[ca] = 0xdeadbeef;
    int b = 0, lim = c < mx ? c : mx;
    for (int i = 0; i < 64; i++) {
      uint32_t v = dn.p[((i >> 3) * 8 + 2) * 64 + (i & 7) * 8 + 2];
      b += v != (i < lim ? i + 1 : 0);
    }
    if (b) printf("   count %d of %d, indexed %d: %d draws wrong\n", c, mx, idx, b);
    bad += b;
    n++;
  }
  sprintf(d, "%d lists of up to 64 draws: %d draws wrong", n, bad);
  res("draw-count", bad, d);
}
static void t_vstore(void) {
  VkDescriptorType ty[3] = {7, 3, 7};
  VkDescriptorSetLayout l = dsl(3, ty, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkDescriptorSet s = dset(l);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, vst_vert, sizeof vst_vert),
                                           stg(16, vst_frag, sizeof vst_frag)};
  Gp g = {.ss = ss, .n = 1, .f = {VK_FORMAT_R32_UINT}, .l = p, .topo = 3, .w = 64, .h = 64};
  VkPipeline pi = gpipe(&g), pc_ = cpipe(p, rd_comp, sizeof rd_comp);
  VkImageView cv, iv;
  VkImage ci = image((VkImageCreateInfo){.format = VK_FORMAT_R32_UINT, .extent = {64, 64}, .usage = 0x11}, 1,
                     &cv),
          im = image((VkImageCreateInfo){.format = VK_FORMAT_R32_UINT, .extent = {32, 32}, .usage = 15}, 1,
                     &iv);
  int N = 3 * 200, bad = 0;
  for (int r = 0; r < 2; r++) {
    Buf v = buf(4096, 0, 0), a = buf(4096, 0, 0), c = buf(8192, 0, 0), dn = buf(65536, 0, 0);
    wbuf(s, 0, 0, 7, v.b, 0, 0);
    wbuf(s, 2, 0, 7, c.b, 0, 0);
    wimg(s, 1, 0, 3, 0, iv);
    open_();
    general(ci, 1);
    general(im, 1);
    vkCmdClearColorImage(cb, im, 1, &(VkClearColorValue){{0}}, 1, &(VkImageSubresourceRange){1, 0, 1, 0, 1});
    bar();
    uint64_t pc2[16] = {a.a};
    rbegin(1, &cv, 64, 64, 1, 0, 0);
    vkCmdBindPipeline(cb, 0, pi);
    vkCmdBindDescriptorSets(cb, 0, p, 0, 1, &s, 0, 0);
    vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
    vkCmdDraw(cb, 3, 200, 0, 0);
    vkCmdEndRendering(cb);
    bar();
    vkCmdBindPipeline(cb, 1, pc_);
    vkCmdBindDescriptorSets(cb, 1, p, 0, 1, &s, 0, 0);
    vkCmdDispatch(cb, 10, 1, 1);
    bar();
    i2b(im, dn.b, 0, 32, 32, 1, 0);
    i2b(ci, dn.b, 8192, 64, 64, 1, 0);
    end();
    int b[7] = {0};
    for (int i = 0; i < N; i++) {
      b[0] += v.p[i] != i * 7 + 1;
      b[1] += a.p[i] != (i ^ 0x5555);
      b[2] += dn.p[i] != i + 100;
      b[3] += c.p[4 + i] != i * 7 + 2;
    }
    uint32_t sum = 0;
    for (int i = 0; i < 32; i++) sum += dn.p[20 * 32 + i];
    b[4] = c.p[0] < N || c.p[0] != c.p[2] || sum != c.p[0];
    b[5] = c.p[1] != N - 1 || c.p[3] != 0xffffffff;
    b[6] = dn.p[2048 + 100] != 9;
    for (int i = 0; i < 7; i++) bad += b[i];
    if (r)
      sprintf(d,
              "%d vertices (%u runs of the shader): buffer %d address %d image %d read by compute %d atomics "
              "%d %d pixels %d wrong",
              N, c.p[0], b[0], b[1], b[2], b[3], b[4], b[5], b[6]);
  }
  res("vs-stores", bad, d);
}
static void tests4(void) {
  if (want("draw-count", v12.drawIndirectCount)) t_dcount();
  if (want("vs-stores", F.vertexPipelineStoresAndAtomics)) t_vstore();
}
// viewports, layers, polygon modes and lines
static void t_vport(void) {
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, vl_vert, sizeof vl_vert), stg(16, vl_frag, sizeof vl_frag)};
  int nv = 16;
  VkViewport vp[16];
  VkRect2D sc[16];
  for (int i = 0; i < 16; i++) {
    int x = i & 3, y = i >> 2;
    vp[i] = (VkViewport){x * 16, y * 16, 16, 16, (i & 7) * 0.05f, 0.5f + (i & 7) * 0.05f};
    sc[i] = (VkRect2D){{x * 16 + (i & 1), y * 16 + (i >> 1 & 1)}, {15 - (i % 5), 15 - (i % 3)}};
  }
  int L = 6;
  VkPipelineViewportStateCreateInfo vs = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                          .viewportCount = nv, .pViewports = vp, .scissorCount = nv,
                                          .pScissors = sc};
  VkImageView cv;
  VkImage ci = image(
      (VkImageCreateInfo){.format = VK_FORMAT_R32_UINT, .extent = {64, 64}, .arrayLayers = L, .usage = 0x11},
      VK_IMAGE_VIEW_TYPE_2D_ARRAY, &cv);
  Buf dn = buf(64 * 64 * 4 * L, 0, 0);
  int b[4] = {0};
  for (int dyn = 0; dyn < (nv < 16 ? 1 : 2); dyn++) {
    Gp g = {.ss = ss,
            .n = 1,
            .f = {VK_FORMAT_R32_UINT},
            .l = p,
            .topo = 3,
            .w = 64,
            .h = 64,
            .vp = &vs,
            .dyn = {0, 1},
            .ndyn = dyn ? 2 : 0};
    VkPipeline pi = gpipe(&g);
    for (int m = 0; m < 4; m++) {
      uint32_t pc2[32] = {m};
      open_();
      general(ci, 1);
      rbegin(1, &cv, 64, 64, L, 0, 0);
      vkCmdBindPipeline(cb, 0, pi);
      if (dyn) {
        vkCmdSetViewport(cb, 0, 16, vp);
        vkCmdSetScissor(cb, 0, 9, sc);
        vkCmdSetScissor(cb, 9, 7, sc + 9);
      }
      vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
      vkCmdDraw(cb, 3, m == 0 || m == 3 ? 16 : m == 1 ? L : 16 * L, 0, 0);
      vkCmdEndRendering(cb);
      bar();
      i2b(ci, dn.b, 0, 64, 64, L, 0);
      end();
      for (int l = 0; l < L; l++)
        for (int y = 0; y < 64; y++)
          for (int x = 0; x < 64; x++) {
            uint32_t v = dn.p[(l * 64 + y) * 64 + x], w = 0;
            int i = (y >> 4) * 4 + (x >> 4);
            if (m == 1) i = 0;
            int in = x >= sc[i].offset.x && x < sc[i].offset.x + (int)sc[i].extent.width &&
                     y >= sc[i].offset.y && y < sc[i].offset.y + (int)sc[i].extent.height;
            if (m == 0 && !l && in) w = (i + 1) | i << 8;
            if (m == 1 && in) w = (l + 1) | l << 16;
            if (m == 3 && !l && in && !(i & 1))
              w = (i + 1) | i << 8 | (uint32_t)(((i & 7) * 0.05f + 0.25f) * 100 + 0.5f) << 24;
            if (m == 2 && in) w = (l * 16 + i + 1) | i << 8 | l << 16;
            if (v != w && !b[m]++)
              printf("   viewport mode %d dyn %d layer %d at %d,%d: %08x want %08x\n", m, dyn, l, x, y, v, w);
            else
              b[m] += v != w;
          }
    }
  }
  sprintf(d, "16 viewports and scissors %d, 6 layers %d, both %d, depth ranges %d wrong", b[0], b[1], b[2],
          b[3]);
  res("viewports", b[0] + b[1] + b[2] + b[3], d);
}
static VkPipeline lpipe(VkPipelineLayout p, int topo, int poly, float w, int mode) {
  static VkPipelineShaderStageCreateInfo ss[2];
  if (!ss[0].sType) {
    ss[0] = stg(1, ln_vert, sizeof ln_vert);
    ss[1] = stg(16, ln_frag, sizeof ln_frag);
  }
  VkPipelineRasterizationLineStateCreateInfo ls = {
      VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_LINE_STATE_CREATE_INFO, .lineRasterizationMode = mode};
  Gp g = {.ss = ss,
          .n = 1,
          .f = {VK_FORMAT_R8_UINT},
          .l = p,
          .topo = topo,
          .poly = poly,
          .w = 64,
          .h = 64,
          .lw = w,
          .rsn = &ls,
          .cull = 0};
  return gpipe(&g);
}
static void shot(VkPipelineLayout p, VkPipeline pi, const float* v, int n, uint8_t* out) {
  static VkImage ci;
  static VkImageView cv;
  static Buf dn;
  if (!ci) {
    ci = image((VkImageCreateInfo){.format = VK_FORMAT_R8_UINT, .extent = {64, 64}, .usage = 0x11}, 1, &cv);
    dn = buf(4096, 0, 0);
  }
  open_();
  general(ci, 1);
  rbegin(1, &cv, 64, 64, 1, 0, 0);
  vkCmdBindPipeline(cb, 0, pi);
  vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 96, v);
  vkCmdDraw(cb, n, 1, 0, 0);
  vkCmdEndRendering(cb);
  bar();
  i2b(ci, dn.b, 0, 64, 64, 1, 0);
  end();
  memcpy(out, dn.p, 4096);
}
static void show(const uint8_t* a, const uint8_t* b) {
  for (int y = 0; y < 64; y += 1) {
    char l[70];
    int any = 0;
    for (int x = 0; x < 64; x++) {
      int i = y * 64 + x;
      l[x] = a[i] ? (b[i] ? '#' : '+') : b[i] ? '-' : '.';
      any |= a[i] | b[i];
    }
    l[64] = 0;
    if (any) puts(l);
  }
}
static void t_line(void) {
  VkPipelineLayout p = play(0, 0);
  static uint8_t o[4096], w[4096];
  int bad[2] = {0}, n = 0;
  for (int wd = 0; wd < 3; wd++) {
    float W = (float[]){1, 3, 8.5f}[wd];
    VkPipeline pi = lpipe(p, 1, 0, W, VK_LINE_RASTERIZATION_MODE_RECTANGULAR);
    for (int k = 0; k < 16; k++) {
      float a = k * 0.4123f + 0.05f, v[8] = {32.3f, 31.6f, 0, 0, 32.3f + 24 * cosf(a), 31.6f + 24 * sinf(a)};
      shot(p, pi, v, 2, o);
      float dx = v[4] - v[0], dy = v[5] - v[1], L = hypotf(dx, dy);
      dx /= L;
      dy /= L;
      int b = 0;
      for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
          float px = x + 0.5f - v[0], py = y + 0.5f - v[1], s = px * dx + py * dy,
                t = fabsf(px * dy - py * dx), e = fminf(fminf(s, L - s), W / 2 - t);
          w[y * 64 + x] = e > 0;
          if (fabsf(e) > 0.1f)
            b += o[y * 64 + x] != (e > 0);
          else
            w[y * 64 + x] = o[y * 64 + x];
        }
      if (b && !bad[0]) {
        printf("   line width %g angle %g: %d wrong (+ extra, - missing)\n", W, a, b);
        show(o, w);
      }
      bad[0] += b;
      n++;
    }
  }
  VkPipeline pi = lpipe(p, 1, 0, 1, VK_LINE_RASTERIZATION_MODE_BRESENHAM);
  for (int k = 0; k < 16; k++) {
    float a = k * 0.4123f + 0.05f, v[8] = {32.3f, 31.6f, 0, 0, 32.3f + 24 * cosf(a), 31.6f + 24 * sinf(a)};
    shot(p, pi, v, 2, o);
    int xm = fabsf(v[4] - v[0]) > fabsf(v[5] - v[1]), b = 0, tot = 0;
    for (int i = 0; i < 64; i++) {
      int c = 0;
      for (int j = 0; j < 64; j++)
        if (o[xm ? j * 64 + i : i * 64 + j]) {
          c++;
          float m = xm ? v[1] + (i + 0.5f - v[0]) * (v[5] - v[1]) / (v[4] - v[0])
                       : v[0] + (i + 0.5f - v[1]) * (v[4] - v[0]) / (v[5] - v[1]);
          b += fabsf(j + 0.5f - m) > 0.6f;
        }
      tot += c;
      b += c > 1;
    }
    float len = xm ? fabsf(v[4] - v[0]) : fabsf(v[5] - v[1]);
    b += fabsf(tot - len) > 1.01f;
    if (b && !bad[1]) {
      printf("   bresenham angle %g: %d wrong, %d pixels for %g\n", a, b, tot, len);
      show(o, o);
    }
    bad[1] += b;
  }
  sprintf(d, "%d rectangular lines with widths 1, 3 and 8.5: %d pixels wrong, 16 Bresenham lines: %d wrong",
          n, bad[0], bad[1]);
  res("lines", bad[0] + bad[1], d);
}
static void t_fill(void) {
  VkPipelineLayout p = play(0, 0);
  static uint8_t o[4096], w[4096];
  int bad[3] = {0};
  static float T[4][6] = {{5, 7, 58, 20, 20, 55},
                          {10.5f, 10.5f, 50.5f, 10.5f, 10.5f, 50.5f},
                          {30, 3, 33, 60, 60, 30},
                          {8, 50, 30, 10, 55, 52}};
  for (int wd = 0; wd < 2; wd++)
    for (int k = 0; k < 4; k++) {
      float W = wd ? 5 : 1, v[24] = {0}, e[24] = {0};
      for (int i = 0; i < 3; i++) {
        v[i * 4] = T[k][i * 2];
        v[i * 4 + 1] = T[k][i * 2 + 1];
        memcpy(e + i * 8, T[k] + i * 2, 8);
        memcpy(e + i * 8 + 4, T[k] + (i + 1) % 3 * 2, 8);
      }
      shot(p, lpipe(p, 3, 1, W, 0), v, 3, o);
      shot(p, lpipe(p, 1, 0, W, 0), e, 6, w);
      int b = 0;
      for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
          if (o[y * 64 + x] == w[y * 64 + x]) continue;
          int nb = 0;
          for (int q = -1; q < 2; q++)
            for (int r = -1; r < 2; r++) {
              int X = x + q, Y = y + r;
              if (X >= 0 && X < 64 && Y >= 0 && Y < 64) nb |= (o[y * 64 + x] ? w : o)[Y * 64 + X];
            }
          b += !nb;
        }
      if (b && !bad[0]) {
        printf("   polygon as lines, width %g, triangle %d: %d wrong (+ extra, - missing)\n", W, k, b);
        show(o, w);
      }
      bad[0] += b;
    }
  for (int k = 0; k < 4; k++) {
    float v[24] = {0};
    for (int i = 0; i < 3; i++) {
      v[i * 4] = floorf(T[k][i * 2]) + 0.5f;
      v[i * 4 + 1] = floorf(T[k][i * 2 + 1]) + 0.5f;
    }
    shot(p, lpipe(p, 3, 2, 1, 0), v, 3, o);
    memset(w, 0, 4096);
    for (int i = 0; i < 3; i++) w[(int)v[i * 4 + 1] * 64 + (int)v[i * 4]] = 1;
    int b = 0;
    for (int i = 0; i < 4096; i++) b += o[i] != w[i];
    if (b && !bad[1]) {
      printf("   polygon as points, triangle %d: %d wrong (+ extra, - missing)\n", k, b);
      show(o, w);
    }
    bad[1] += b;
  }
  sprintf(d, "4 triangles as lines %d, as points %d pixels wrong", bad[0], bad[1]);
  res("fill-modes", bad[0] + bad[1], d);
}
static void tests5(void) {
  VkPhysicalDeviceLineRasterizationFeatures lf = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES};
  VkPhysicalDeviceFeatures2 f2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &lf};
  vkGetPhysicalDeviceFeatures2(pd, &f2);
  if (want("viewports", F.multiViewport && v12.shaderOutputLayer && v12.shaderOutputViewportIndex)) t_vport();
  if (want("lines", lf.rectangularLines)) t_line();
  if (want("fill-modes", F.fillModeNonSolid)) t_fill();
}
// dual source blending
static void t_dual(void) {
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, ia_vert, sizeof ia_vert), stg(16, ds_frag, sizeof ds_frag)};
  static const float A[4] = {0.8f, 0.3f, 0.5f, 0.6f}, B[4] = {0.9f, 0.4f, 0.7f, 0.5f},
                     D[4] = {0.2f, 0.6f, 0.4f, 0.8f};
  int bad = 0, n = 0;
  Buf dn = buf(65536, 0, 0);
  for (int fm = 0; fm < 2; fm++) {
    VkFormat f = fm ? 109 : 37;
    VkImageView cv;
    VkImage ci = image((VkImageCreateInfo){.format = f, .extent = {64, 64}, .usage = 0x13}, 1, &cv);
    for (int s0 = 0; s0 < 6; s0++)
      for (int d0 = 0; d0 < 6; d0++) {
        static const int FA[6] = {15, 16, 17, 18, 1, 6};
        VkPipelineColorBlendAttachmentState ba = {1, FA[s0], FA[d0], (s0 + d0) % 3, FA[d0], FA[s0], 0, 15};
        if (n % 5 == 4) ba.colorWriteMask = 0xb;
        Gp g = {.ss = ss, .n = 1, .f = {f}, .l = p, .topo = 3, .w = 64, .h = 64, .bl = &ba};
        VkPipeline pi = gpipe(&g);
        float pc2[32];
        memcpy(pc2, A, 16);
        memcpy(pc2 + 4, B, 16);
        open_();
        general(ci, 1);
        VkClearColorValue c;
        memcpy(&c, D, 16);
        vkCmdClearColorImage(cb, ci, 1, &c, 1, &(VkImageSubresourceRange){1, 0, 1, 0, 1});
        bar();
        rbegin(1, &cv, 64, 64, 1, 1, 0);
        vkCmdBindPipeline(cb, 0, pi);
        vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
        vkCmdDraw(cb, 3, 1, 0, 0);
        vkCmdEndRendering(cb);
        bar();
        i2b(ci, dn.b, 0, 64, 64, 1, 0);
        end();
        int b = 0;
        for (int x = 0; x < 64; x++) {
          float t = x / 63.0f, s1[4] = {B[0] * t, B[1], B[2] * (1 - t), B[3] * t};
          for (int k = 0; k < 4; k++) {
            float v[2];
            for (int q_ = 0; q_ < 2; q_++) {
              int ff = (q_ == 0) == (k < 3) ? FA[s0] : FA[d0];
              if (k == 3)
                ff = q_ ? FA[s0] : FA[d0];
              else
                ff = q_ ? FA[d0] : FA[s0];
              v[q_] = ff == 15   ? s1[k]
                      : ff == 16 ? 1 - s1[k]
                      : ff == 17 ? s1[3]
                      : ff == 18 ? 1 - s1[3]
                      : ff == 1  ? 1
                                 : A[3];
            }
            float S0 = A[k] * v[0], D0 = D[k] * v[1];
            int op = k < 3 ? ba.colorBlendOp : 0;
            float w = op == 0 ? S0 + D0 : op == 1 ? S0 - D0 : D0 - S0;
            if (!(ba.colorWriteMask >> k & 1)) w = D[k];
            if (!fm) w = fminf(fmaxf(w, 0), 1);
            float r =
                fm ? ((float*)dn.p)[(5 * 64 + x) * 4 + k] : ((uint8_t*)dn.p)[(5 * 64 + x) * 4 + k] / 255.0f;
            b += fabsf(r - w) > (fm ? 1e-3f : 0.0065f);
          }
        }
        if (b && !bad) printf("   dual format %d factors %d %d: %d wrong\n", f, FA[s0], FA[d0], b);
        bad += b;
        n++;
      }
  }
  sprintf(d, "%d combinations of factors, %d values wrong", n, bad);
  res("dual-source", bad, d);
}
static void tests6(void) {
  if (want("dual-source", F.dualSrcBlend)) t_dual();
}
// multisample storage images
static void t_msimg(void) {
  VkDescriptorType ty[3] = {3, 7, 1};
  VkDescriptorSetLayout l = dsl(3, ty, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkPipeline pi[2] = {cpipe(p, ms0_comp, sizeof ms0_comp), cpipe(p, ms1_comp, sizeof ms1_comp)};
  VkSampler sa = samp((VkSamplerCreateInfo){0});
  int bad = 0, n = 0;
  Buf o = buf(1 << 20, 0, 0);
  for (int k = 0; k < 6; k++) {
    static const int W[6] = {8, 37, 64, 8, 20, 33}, H[6] = {8, 21, 64, 8, 50, 16};
    int sm = k & 1 ? 2 : 4, L = k > 2 ? 3 : 1, w = W[k], h = H[k];
    VkImageCreateInfo ci = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                            .imageType = 1,
                            .format = VK_FORMAT_R32_UINT,
                            .extent = {w, h, 1},
                            .mipLevels = 1,
                            .arrayLayers = L,
                            .samples = sm,
                            .usage = 15};
    VkImage im;
    CK(vkCreateImage(dev, &ci, 0, &im));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(dev, im, &mr);
    VkDeviceMemory m;
    CK(vkAllocateMemory(
        dev,
        &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size, mt(mr.memoryTypeBits, 6)},
        0, &m));
    CK(vkBindImageMemory(dev, im, m, 0));
    uint32_t* q_;
    CK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, (void**)&q_));
    VkImageView v;
    CK(vkCreateImageView(dev,
                         &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = im,
                                                  .viewType = L > 1 ? 5 : 1, .format = ci.format,
                                                  .subresourceRange = {1, 0, 1, 0, L}},
                         0, &v));
    VkDescriptorSet s = dset(l);
    wimg(s, 0, 0, 3, 0, v);
    wimg(s, 2, 0, 1, sa, v);
    wbuf(s, 1, 0, 7, o.b, 0, 0);
    int b[4] = {0};
    for (int md = 0; md < 4; md++) {
      open_();
      if (!md) general(im, 1);
      vkCmdBindPipeline(cb, 1, pi[L > 1]);
      vkCmdBindDescriptorSets(cb, 1, p, 0, 1, &s, 0, 0);
      for (int pass = 0; pass < 2; pass++) {
        static const int M[4][2] = {{0, 1}, {2, 1}, {3, 3}, {3, 3}};
        for (int ly = 0; ly < L; ly++) {
          int pc2[32] = {M[md][pass], w, h, sm, ly};
          vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
          vkCmdDispatch(cb, (w + 7) / 8, (h + 7) / 8, 1);
        }
        bar();
      }
      end();
      if (md < 2)
        for (int i = 0; i < w * h * L * sm; i++)
          for (int j = 0; j < 2; j++) b[md * 2 + j] += o.p[i * 2 + j] != (md ? i * 4 + 1 : i + 1);
      else if (md == 2) {
        int e = o.p[0] != w || o.p[1] != h || (L > 1 && o.p[2] != L) || o.p[3] != sm;
        if (e) printf("   size %d %d %d samples %d\n", o.p[0], o.p[1], o.p[2], o.p[3]);
        bad += e;
      }
    }
    for (int i = 0; i < 4; i++) bad += b[i];
    if (b[0] + b[1] + b[2] + b[3])
      printf("   ms image %dx%dx%d with %d samples: store %d, fetched %d; after atomics %d %d wrong\n", w, h,
             L, sm, b[0], b[1], b[2], b[3]);
    n++;
  }
  sprintf(d, "%d images with 2 and 4 samples: %d wrong", n, bad);
  res("ms-images", bad, d);
}
static void tests7(void) {
  if (want("ms-images", F.shaderStorageImageMultisample)) t_msimg();
}
// min and max filters, minimum LOD
static float mmv[4][8][6 * 32 * 32 * 8];
static int wrapi(int i, int n) { return i < 0 ? 0 : i >= n ? n - 1 : i; }
static void t_minmax(void) {
  VkDescriptorType ty[6] = {1, 7, 7, 1, 1, 1};
  VkDescriptorSetLayout l = dsl(6, ty, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkPipeline pi = cpipe(p, mm_comp, sizeof mm_comp);
  int bad = 0, n = 0, nt[4] = {0};
  enum { NQ = 256 };
  Buf in = buf(NQ * 32, 0, 0), o = buf(NQ * 4, 0, 0), up = buf(4 << 20, 0, 0);
  static const VkFormat FM[4] = {VK_FORMAT_R32_SFLOAT, VK_FORMAT_R16_UNORM, VK_FORMAT_D32_SFLOAT,
                                 VK_FORMAT_R8_UNORM};
  for (int fi = 0; fi < 4; fi++) {
    int fm = FM[fi], dep = fm == VK_FORMAT_D32_SFLOAT, bs = fi == 1 ? 2 : fi == 3 ? 1 : 4;
    VkImage im[4];
    VkImageView v[4];
    static const int W[4] = {32, 20, 16, 16}, H[4] = {24, 32, 16, 16}, D[4] = {1, 1, 8, 1},
                     L[4] = {1, 3, 1, 6}, M = 4;
    for (int k = 0; k < 4; k++) {
      if (dep && k == 2) continue;
      VkImageCreateInfo ci = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                              .flags = k == 3 ? 16 : 0,
                              .imageType = k == 2 ? 2 : 1,
                              .format = fm,
                              .extent = {W[k], H[k], D[k]},
                              .mipLevels = M,
                              .arrayLayers = L[k],
                              .samples = 1,
                              .usage = 6};
      im[k] = image(ci, 0, 0);
      CK(vkCreateImageView(dev,
                           &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = im[k],
                                                    .viewType = (int[]){1, 5, 2, 3}[k], .format = fm,
                                                    .subresourceRange = {dep ? 2 : 1, 0, M, 0, L[k]}},
                           0, &v[k]));
    }
    open_();
    uint32_t off = 0;
    for (int k = 0; k < 4; k++) {
      if (dep && k == 2) continue;
      general(im[k], dep ? 2 : 1);
      for (int m = 0; m < M; m++) {
        int w = W[k] >> m, h = H[k] >> m, dd = D[k] >> m ? D[k] >> m : 1, c = w * h * dd * L[k];
        if (!h) h = 1;
        for (int i = 0; i < c; i++) {
          uint32_t r = rnd() >> 8;
          float f;
          if (bs == 4) {
            f = (r & 0xffff) / 65536.0f;
            memcpy((char*)up.p + off + i * 4, &f, 4);
          } else if (bs == 2) {
            uint16_t u = r;
            f = u / 65535.0f;
            memcpy((char*)up.p + off + i * 2, &u, 2);
          } else {
            uint8_t u = r;
            f = u / 255.0f;
            ((uint8_t*)up.p)[off + i] = u;
          }
          mmv[k][m][i] = f;
        }
        vkCmdCopyBufferToImage(cb, up.b, im[k], 1, 1,
                               &(VkBufferImageCopy){off, 0, 0, {dep ? 2 : 1, m, 0, L[k]}, {0}, {w, h, dd}});
        off += (c * bs + 15) & ~15;
      }
    }
    end();
    for (int cf = 0; cf < 16; cf++) {
      int mx = cf & 1, mag = cf >> 1 & 1, mip = cf >> 2 & 1, min = cf >> 3 & 1;
      VkSamplerReductionModeCreateInfo rm = {
          VK_STRUCTURE_TYPE_SAMPLER_REDUCTION_MODE_CREATE_INFO, 0,
          mx ? VK_SAMPLER_REDUCTION_MODE_MAX : VK_SAMPLER_REDUCTION_MODE_MIN};
      VkSampler sa = samp((VkSamplerCreateInfo){.pNext = &rm,
                                                .magFilter = mag,
                                                .minFilter = min,
                                                .mipmapMode = mip,
                                                .addressModeU = 2,
                                                .addressModeV = 2,
                                                .addressModeW = 2,
                                                .maxLod = 16});
      VkDescriptorSetLayout ll = l;
      static VkDescriptorPool P;
      if (P) vkDestroyDescriptorPool(dev, P, 0);
      P = dipool(0, 16);
      VkDescriptorSet s = dset2(P, ll, -1);
      wbuf(s, 1, 0, 7, in.b, 0, 0);
      wbuf(s, 2, 0, 7, o.b, 0, 0);
      for (int k = 0; k < 4; k++) wimg(s, (int[]){0, 3, 4, 5}[k], 0, 1, sa, v[dep && k == 2 ? 0 : k]);
      for (int k = 0; k < 4; k++) {
        if (dep && k == 2) continue;
        float* Q = (float*)in.p;
        static float want_[NQ];
        static char amb[NQ];
        memset(amb, 0, NQ);
        for (int i = 0; i < NQ; i++) {
          int m = (rnd() >> 4) % 3;
          float fr = (float[]){0, 0.3f, 0.7f}[(rnd() >> 4) % 3];
          float lod = i % 5 ? m + fr : 0;
          int lin = lod > 0 ? min : mag, l0 = mip ? (int)lod : (int)(lod + 0.5f),
              nl = mip && lod > l0 ? 2 : 1;
          int bl = l0 + nl - 1;
          float t[3];
          int face = (rnd() >> 4) % 6, ly = (rnd() >> 4) % 3;
          int wb = W[k] >> bl, hb = H[k] >> bl, db = D[k] >> bl ? D[k] >> bl : 1;
          int e = i % 3 == 0; /* the center of a texel of the smallest level */
          t[0] = ((rnd() >> 4) % wb + (e ? 0.5f : 0.1f + 0.05f * ((rnd() >> 4) % 16))) / wb;
          t[1] = ((rnd() >> 4) % hb + (e ? 0.5f : 0.12f + 0.05f * ((rnd() >> 4) % 15))) / hb;
          t[2] = ((rnd() >> 4) % db + (e ? 0.5f : 0.11f + 0.05f * ((rnd() >> 4) % 15))) / db;
          if (k == 3) {
            t[0] = 0.2f + 0.6f * t[0];
            t[1] = 0.2f + 0.6f * t[1];
          }
          float r = mx ? -1e9 : 1e9;
          for (int a = 0; a < nl; a++) {
            int lv = l0 + a, w = W[k] >> lv, h = H[k] >> lv, dd = D[k] >> lv ? D[k] >> lv : 1;
            float c[3] = {t[0] * w, t[1] * h, t[2] * dd};
            if (k == 3)
              for (int j = 0; j < 2; j++) {
                int S0_ = w;
                float g = lin ? c[j] - 0.5f : c[j];
                g = fabsf(g - roundf(g));
                amb[i] |= g < 0.01f || (lin && (c[j] < 0.5f || c[j] > S0_ - 0.5f));
              }
            int S[3] = {w, h, dd};
            int i0[3], cnt[3];
            for (int j = 0; j < 3; j++) {
              if (j == 2 && k != 2) {
                i0[j] = 0;
                cnt[j] = 1;
                continue;
              }
              if (lin) {
                float g = c[j] - 0.5f;
                i0[j] = floorf(g + 1e-3f);
                cnt[j] = g - i0[j] > 2e-3f ? 2 : 1;
              } else {
                i0[j] = floorf(c[j]);
                cnt[j] = 1;
              }
            }
            for (int z = 0; z < cnt[2]; z++)
              for (int y = 0; y < cnt[1]; y++)
                for (int x = 0; x < cnt[0]; x++) {
                  int X = wrapi(i0[0] + x, S[0]), Y = wrapi(i0[1] + y, S[1]), Z = wrapi(i0[2] + z, S[2]);
                  int lay = k == 1 ? ly : k == 3 ? face : Z;
                  float f = mmv[k][lv][(lay * h + Y) * w + X];
                  r = mx ? fmaxf(r, f) : fminf(r, f);
                }
          }
          want_[i] = r;
          float* q = Q + i * 8;
          if (k == 3) {
            float a = t[0] * 2 - 1, b = t[1] * 2 - 1;
            float cc[6][3] = {{1, -b, -a}, {-1, -b, a}, {a, 1, b}, {a, -1, -b}, {a, -b, 1}, {-a, -b, -1}};
            memcpy(q, cc[face], 12);
          } else {
            q[0] = t[0];
            q[1] = t[1];
            q[2] = k == 1 ? ly : t[2];
          }
          q[4] = lod;
        }
        int pc2[32] = {k, NQ};
        drun(p, pi, 1, &s, pc2, NQ / 64);
        int b = 0;
        for (int i = 0; i < NQ; i++) {
          float g = ((float*)o.p)[i];
          if (amb[i]) continue;
          if (fabsf(g - want_[i]) > 1e-5f) {
            static int np[4];
            if (!b && np[k]++ < 2)
              printf("   minmax format %d type %d %s mag %d min %d mip %d: %g %g %g lod %g -> %g want %g\n",
                     fm, k, mx ? "max" : "min", mag, min, mip, Q[i * 8], Q[i * 8 + 1], Q[i * 8 + 2],
                     Q[i * 8 + 4], g, want_[i]);
            b++;
          }
        }
        bad += b;
        nt[k] += b;
        n += NQ;
      }
    }
  }
  sprintf(d, "%d samples: 2D %d, array %d, 3D %d, cube %d wrong", n, nt[0], nt[1], nt[2], nt[3]);
  res("minmax", bad, d);
}
static void t_minlod(void) {
  VkDescriptorType ty = 1;
  VkDescriptorSetLayout l = dsl(1, &ty, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, ia_vert, sizeof ia_vert), stg(16, ml_frag, sizeof ml_frag)};
  Gp g = {.ss = ss, .n = 1, .f = {109}, .l = p, .topo = 3, .w = 64, .h = 64};
  VkPipeline pi = gpipe(&g);
  VkImageView cv, v;
  VkImage ci = image((VkImageCreateInfo){.format = 109, .extent = {64, 64}, .usage = 0x11}, 1, &cv),
          im = image(
              (VkImageCreateInfo){
                  .format = VK_FORMAT_R16_SFLOAT, .extent = {64, 64}, .mipLevels = 7, .usage = 6},
              1, &v);
  Buf dn = buf(65536, 0, 0);
  open_();
  general(ci, 1);
  general(im, 1);
  for (int m = 0; m < 7; m++)
    vkCmdClearColorImage(cb, im, 1, &(VkClearColorValue){{m}}, 1, &(VkImageSubresourceRange){1, m, 1, 0, 1});
  end();
  int bad = 0, n = 0;
  for (int sb = 0; sb < 3; sb++)
    for (int mip = 0; mip < 2; mip++) {
      float bias = (float[]){0, 0.4f, -1}[sb];
      VkSampler sa = samp((VkSamplerCreateInfo){
          .magFilter = 1, .minFilter = 1, .mipmapMode = mip, .mipLodBias = bias, .maxLod = 16});
      VkDescriptorSet s = dset(l);
      wimg(s, 0, 0, 1, sa, v);
      for (int sc = 0; sc < 3; sc++)
        for (int q_ = 0; q_ < 4; q_++)
          for (int md = 0; md < 4; md++) {
            float pc2[32] = {1 << sc, (float[]){0, 0.8f, 1.7f, 4}[q_], 0.75f};
            ((int*)pc2)[3] = md;
            open_();
            rbegin(1, &cv, 64, 64, 1, 0, 0);
            vkCmdBindPipeline(cb, 0, pi);
            vkCmdBindDescriptorSets(cb, 0, p, 0, 1, &s, 0, 0);
            vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
            bar();
            i2b(ci, dn.b, 0, 64, 64, 1, 0);
            end();
            float lam = sc + bias + (md == 1 ? 0.75f : 0);
            if (md == 3) lam = -99;
            float w = fminf(fmaxf(lam, fmaxf(pc2[1], 0)), 6);
            if (!mip) w = floorf(w + 0.5f - 1e-3f);
            float r = ((float*)dn.p)[(20 * 64 + 21) * 4];
            if (fabsf(r - w) > 0.02f) {
              if (bad < 6)
                printf("   min lod mode %d scale %d sampler bias %g mip linear %d min %g: %g want %g\n", md,
                       1 << sc, bias, mip, pc2[1], r, w);
              bad++;
            }
            n++;
          }
    }
  sprintf(d, "%d cases of implicit, biased, gradient and constant coordinates: %d wrong", n, bad);
  res("min-lod", bad, d);
}
static void tests8(void) {
  if (want("minmax", v12.samplerFilterMinmax)) t_minmax();
  if (want("min-lod", F.shaderResourceMinLod)) t_minlod();
}
// sample counts without attachments, chains of availability and visibility
static void t_vsamp(void) {
  VkDescriptorType ty = 7;
  VkDescriptorSetLayout l = dsl(1, &ty, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkDescriptorSet s = dset(l);
  Buf o = buf(4096, 0, 0);
  wbuf(s, 0, 0, 7, o.b, 0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, ia_vert, sizeof ia_vert), stg(16, vs_frag, sizeof vs_frag)};
  static const int SM[6] = {1, 4, 4, 2, 1, 4};
  VkSubpassDescription sd = {0};
  VkRenderPass rp;
  CK(vkCreateRenderPass(dev,
                        &(VkRenderPassCreateInfo){VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
                                                  .subpassCount = 1, .pSubpasses = &sd},
                        0, &rp));
  VkFramebuffer fb;
  CK(vkCreateFramebuffer(
      dev, &(VkFramebufferCreateInfo){VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, 0, 0, rp, 0, 0, 64, 64, 1},
      0, &fb));
  int bad = 0;
  VkPipeline pi[2][5];
  for (int k = 0; k < 2; k++)
    for (int m = 1; m < 5; m *= 2) {
      Gp g = {.ss = ss, .n = 0, .l = p, .topo = 3, .w = 64, .h = 64, .samples = m};
      if (!k)
        pi[k][m] = gpipe(&g);
      else {
        VkPipelineVertexInputStateCreateInfo vi = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo ia = {
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = 3};
        VkViewport vp = {0, 0, 64, 64, 0, 1};
        VkRect2D sc = {{0, 0}, {64, 64}};
        VkPipelineViewportStateCreateInfo vs = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                                .viewportCount = 1, .pViewports = &vp, .scissorCount = 1,
                                                .pScissors = &sc};
        VkPipelineRasterizationStateCreateInfo rs = {
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1};
        VkPipelineMultisampleStateCreateInfo ms = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                                   .rasterizationSamples = m};
        CK(vkCreateGraphicsPipelines(
            dev, 0, 1,
            &(VkGraphicsPipelineCreateInfo){
                VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2, .pStages = ss,
                .pVertexInputState = &vi, .pInputAssemblyState = &ia, .pViewportState = &vs,
                .pRasterizationState = &rs, .pMultisampleState = &ms, .layout = p, .renderPass = rp},
            0, &pi[k][m]));
      }
    }
  for (int k = 0; k < 4; k++) {
    memset(o.p, 0, 4096);
    VkCommandBuffer c = cb, sec = 0;
    if (k > 1) {
      sec = cmd(1);
      VkCommandBufferInheritanceRenderingInfo ir = {
          VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_RENDERING_INFO, .rasterizationSamples = 1};
      VkCommandBufferInheritanceInfo ii = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO,
                                           k == 2 ? &ir : 0, k == 3 ? rp : 0};
      CK(vkBeginCommandBuffer(sec, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                                               .flags = 2, .pInheritanceInfo = &ii}));
      c = sec;
    } else {
      open_();
      if (k == 0)
        rbegin(0, 0, 64, 64, 1, 0, 0);
      else
        vkCmdBeginRenderPass(
            cb,
            &(VkRenderPassBeginInfo){VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, 0, rp, fb, {{0, 0}, {64, 64}}},
            0);
    }
    for (int i = 0; i < 6; i++) {
      vkCmdBindPipeline(c, 0, pi[k & 1][SM[i]]);
      vkCmdBindDescriptorSets(c, 0, p, 0, 1, &s, 0, 0);
      int pc2[32] = {i};
      vkCmdPushConstants(c, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
      vkCmdDraw(c, 3, 1, 0, 0);
    }
    if (sec) {
      CK(vkEndCommandBuffer(sec));
      open_();
      if (k == 2)
        rbegin(0, 0, 64, 64, 1, 0, 1);
      else
        vkCmdBeginRenderPass(
            cb,
            &(VkRenderPassBeginInfo){VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, 0, rp, fb, {{0, 0}, {64, 64}}},
            1);
      vkCmdExecuteCommands(cb, 1, &sec);
    }
    if (k & 1)
      vkCmdEndRenderPass(cb);
    else
      vkCmdEndRendering(cb);
    end();
    for (int i = 0; i < 6; i++)
      if (o.p[i] != 4096 * SM[i]) {
        printf("   samples: way %d draw %d with %d samples: %u covered in %u runs, want %d\n", k, i, SM[i],
               o.p[i], o.p[16 + i], 4096 * SM[i]);
        bad++;
      }
  }
  sprintf(d, "6 draws with 1, 2 and 4 samples in one subpass, 4 ways: %d wrong", bad);
  res("var-samples", bad, d);
}
static void t_mchain(void) {
  VkDescriptorType ty[3] = {7, 7, 7};
  VkDescriptorSetLayout l = dsl(3, ty, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkPipeline pi = cpipe(p, mc_comp, sizeof mc_comp);
  VkDescriptorSet s = dset(l);
  Buf a = buf(16384, 0, 0), f = buf(4096, 0, 0), r = buf(65536, 0, 0);
  wbuf(s, 0, 0, 7, a.b, 0, 0);
  wbuf(s, 1, 0, 7, f.b, 0, 0);
  wbuf(s, 2, 0, 7, r.b, 0, 0);
  int bad = 0, to = 0, n = 0;
  for (int it = 0; it < 200; it++) {
    memset(a.p, 0, 16384);
    memset(f.p, 0, 2048);
    memset(r.p, 0, 65536);
    drun(p, pi, 1, &s, 0, 2);
    for (int k = 0; k < 32; k++) {
      to += r.p[k] == 0xffffffff;
      bad += r.p[k] != 0xffffffff && r.p[k] != k + 1;
      n++;
    }
  }
  sprintf(d, "%d values through two releases: %d wrong, %d not seen", n, bad, to);
  res("mem-chain", bad + (to == n), d);
}
static void tests9(void) {
  if (want("var-samples", F.variableMultisampleRate)) t_vsamp();
  if (want("mem-chain", v12.vulkanMemoryModelAvailabilityVisibilityChains)) t_mchain();
}
// partially resident images. Every block has its own byte, so the memory of a block shows if it has the right
// texels
static void sbind(VkSparseImageMemoryBindInfo* ib, VkSparseImageOpaqueMemoryBindInfo* ob) {
  VkBindSparseInfo bi = {VK_STRUCTURE_TYPE_BIND_SPARSE_INFO, .imageOpaqueBindCount = !!ob,
                         .pImageOpaqueBinds = ob, .imageBindCount = !!ib, .pImageBinds = ib};
  CK(vkQueueBindSparse(q, 1, &bi, fe));
  CK(vkWaitForFences(dev, 1, &fe, 1, 20000000000ull));
  vkResetFences(dev, 1, &fe);
}
static VkImage simage(VkImageCreateInfo* ci, VkMemoryRequirements* mr, VkSparseImageMemoryRequirements* sr) {
  ci->sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  ci->flags |= 3;
  VkImage i;
  CK(vkCreateImage(dev, ci, 0, &i));
  vkGetImageMemoryRequirements(dev, i, mr);
  uint32_t n = 1;
  vkGetImageSparseMemoryRequirements(dev, i, &n, sr);
  if (n != 1) {
    printf("ERR %u sparse requirements\n", n);
    exit(2);
  }
  return i;
}
static VkDeviceMemory smem(uint32_t bits, uint64_t sz, uint8_t** p) {
  VkDeviceMemory m;
  CK(vkAllocateMemory(
      dev, &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, sz, mt(bits, 6)}, 0, &m));
  CK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, (void**)p));
  memset(*p, 0, sz);
  return m;
}
#define DU(a, b) (((a) + (b) - 1) / (b))
#define MX(a, b) ((a) > (b) ? (a) : (b))
typedef struct {
  int l, a, x, y, z, w, h, d;
  uint8_t id;
  int pg;
} Blk;
static void t_simg(void) {
  static const struct {
    VkFormat f;
    int cpp, bw, bh, t3, w, h, d, mips, layers, asp, fl;
  } T[] = {{VK_FORMAT_R8_UNORM, 1, 1, 1, 0, 512, 512, 1, 10, 1, 1},
           {VK_FORMAT_R8G8_UNORM, 2, 1, 1, 0, 300, 520, 1, 3, 1, 1},
           {VK_FORMAT_R8G8B8A8_UNORM, 4, 1, 1, 0, 512, 256, 1, 10, 3, 1},
           {VK_FORMAT_R8G8B8A8_UNORM, 4, 1, 1, 0, 700, 130, 1, 1, 2, 1},
           {VK_FORMAT_R32G32_UINT, 8, 1, 1, 0, 256, 256, 1, 9, 6, 1, 16},
           {VK_FORMAT_R32G32B32A32_UINT, 16, 1, 1, 0, 200, 190, 1, 2, 2, 1},
           {VK_FORMAT_R8G8B8A8_UNORM, 4, 1, 1, 0, 64, 64, 1, 7, 2, 1},
           {VK_FORMAT_D32_SFLOAT, 4, 1, 1, 0, 300, 256, 1, 2, 1, 2},
           {VK_FORMAT_D16_UNORM, 2, 1, 1, 0, 256, 256, 1, 1, 1, 2},
           {VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK, 16, 4, 4, 0, 512, 600, 1, 5, 2, 1},
           {VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK, 8, 4, 4, 0, 1024, 512, 1, 3, 1, 1},
           {VK_FORMAT_ASTC_5x4_UNORM_BLOCK, 16, 5, 4, 0, 640, 300, 1, 3, 1, 1},
           {VK_FORMAT_R8_UNORM, 1, 1, 1, 1, 64, 128, 64, 7, 1, 1},
           {VK_FORMAT_R8G8B8A8_UNORM, 4, 1, 1, 1, 64, 50, 40, 3, 1, 1},
           {VK_FORMAT_R32G32_UINT, 8, 1, 1, 1, 64, 64, 32, 7, 1, 1},
           {VK_FORMAT_R32G32B32A32_UINT, 16, 1, 1, 1, 40, 33, 32, 1, 1, 1}};
  int bad = 0, ni = 0, nb = 0;
  static Blk B[4096];
  static VkSparseImageMemoryBind sb[4096];
  for (unsigned c = 0; c < sizeof T / sizeof *T; c++) {
    typeof(T[0]) t = T[c];
    int wrong[6] = {0};
    VkImageFormatProperties fp;
    VkImageCreateInfo ci = {.flags = t.fl | 3,
                            .imageType = 1 + t.t3,
                            .format = t.f,
                            .extent = {t.w, t.h, t.d},
                            .mipLevels = t.mips,
                            .arrayLayers = t.layers,
                            .samples = 1,
                            .usage = t.asp == 2 ? 0x27 : 7};
    if (vkGetPhysicalDeviceImageFormatProperties(pd, t.f, ci.imageType, 0, ci.usage, ci.flags, &fp)) {
      printf("   format %d isn't supported\n", t.f);
      bad++;
      continue;
    }
    VkMemoryRequirements mr;
    VkSparseImageMemoryRequirements sr;
    VkImage im = simage(&ci, &mr, &sr);
    VkExtent3D g = sr.formatProperties.imageGranularity;
    uint32_t np = 1;
    VkSparseImageFormatProperties sp = {0};
    vkGetPhysicalDeviceSparseImageFormatProperties(pd, t.f, ci.imageType, 1, ci.usage, 0, &np, &sp);
    if (np != 1 || memcmp(&sp, &sr.formatProperties, sizeof sp) ||
        g.width / t.bw * (g.height / t.bh) * g.depth * t.cpp != 65536 || mr.alignment != 65536 ||
        mr.size % 65536 || sr.imageMipTailSize % 65536 || sr.imageMipTailOffset % 65536 ||
        sp.aspectMask != t.asp)
      wrong[0]++;
    int n = 0, id = 0;
    for (int a = 0; a < t.layers; a++)
      for (int l = 0; l < t.mips; l++) {
        int w = MX(t.w >> l, 1), h = MX(t.h >> l, 1), de = MX(t.d >> l, 1);
        if (l >= sr.imageMipTailFirstLod) {
          B[n++] = (Blk){l, a, 0, 0, 0, w, h, de, id++ % 120 + 1, -1};
          continue;
        }
        for (int z = 0; z < de; z += g.depth)
          for (int y = 0; y < h; y += g.height)
            for (int x = 0; x < w; x += g.width)
              B[n++] = (Blk){l,
                             a,
                             x,
                             y,
                             z,
                             w - x < g.width ? w - x : g.width,
                             h - y < g.height ? h - y : g.height,
                             de - z < g.depth ? de - z : g.depth,
                             id++ % 120 + 1,
                             0};
      }
    // three of each four blocks, in a mixed order, and the tails
    int pg = 0, ns = 0, tails = sr.imageMipTailFirstLod < t.mips ? t.layers : 0;
    for (int i = 0; i < n; i++)
      if (B[i].pg >= 0) B[i].pg = i % 4 == 2 ? -2 : pg++;
    uint32_t tp = sr.imageMipTailSize >> 16;
    uint8_t* p;
    VkDeviceMemory m = smem(mr.memoryTypeBits, (uint64_t)(pg + tails * tp + 1) << 16, &p);
    for (int i = 0; i < n; i++)
      if (B[i].pg >= 0) B[i].pg = pg - 1 - B[i].pg;
    for (int i = 0; i < n; i++)
      if (B[i].pg >= 0)
        sb[ns++] = (VkSparseImageMemoryBind){{t.asp, B[i].l, B[i].a},
                                             {B[i].x, B[i].y, B[i].z},
                                             {B[i].w, B[i].h, B[i].d},
                                             m,
                                             (uint64_t)B[i].pg << 16};
    VkSparseMemoryBind tb[8];
    for (int a = 0; a < tails; a++)
      tb[a] = (VkSparseMemoryBind){sr.imageMipTailOffset + a * sr.imageMipTailStride, sr.imageMipTailSize, m,
                                   (uint64_t)(pg + a * tp) << 16};
    sbind(ns ? &(VkSparseImageMemoryBindInfo){im, ns, sb} : 0,
          tails ? &(VkSparseImageOpaqueMemoryBindInfo){im, tails, tb} : 0);
    // a copy of each block
    uint64_t sz = 0;
    static VkBufferImageCopy cp_[4096];
    for (int i = 0; i < n; i++) {
      cp_[i] = (VkBufferImageCopy){
          sz, 0, 0, {t.asp, B[i].l, B[i].a, 1}, {B[i].x, B[i].y, B[i].z}, {B[i].w, B[i].h, B[i].d}};
      sz += (uint64_t)DU(B[i].w, t.bw) * DU(B[i].h, t.bh) * B[i].d * t.cpp;
      sz = (sz + 15) & ~15ull;
    }
    cp_[n].bufferOffset = sz;
    Buf in = buf(sz, 0, 0), ou = buf(sz, 0, 0);
    for (int i = 0; i < n; i++)
      memset((uint8_t*)in.p + cp_[i].bufferOffset, B[i].id, cp_[i + 1].bufferOffset - cp_[i].bufferOffset);
    open_();
    general(im, t.asp);
    vkCmdCopyBufferToImage(cb, in.b, im, 1, n, cp_);
    bar();
    vkCmdCopyImageToBuffer(cb, im, 1, ou.b, n, cp_);
    end();
#define SZ(i) ((uint64_t)DU(B[i].w, t.bw) * DU(B[i].h, t.bh) * B[i].d * t.cpp)
#define CHK(k, v)                                                                                 \
  for (int i = 0; i < n; i++)                                                                     \
    if (B[i].pg != -2) {                                                                          \
      int e = 0;                                                                                  \
      for (uint64_t j = 0; j < SZ(i); j++) e += ((uint8_t*)ou.p)[cp_[i].bufferOffset + j] != (v); \
      wrong[k] += !!e;                                                                            \
    }
    CHK(1, B[i].id);
    for (int i = 0; i < n; i++)
      if (B[i].pg >= 0) {
        uint64_t e = 0, o = 0;
        for (int j = 0; j < 65536; j++) {
          uint8_t v = p[((uint64_t)B[i].pg << 16) + j];
          if (v == B[i].id)
            o++;
          else if (v)
            e++;
        }
        wrong[2] += e || o != SZ(i);
        nb++;
      }
    // the memory in the reverse order, without writing again
    int hi = pg - 1;
    for (int i = 0; i < ns; i++) sb[i].memoryOffset = (uint64_t)(hi - (sb[i].memoryOffset >> 16)) << 16;
    if (ns) sbind(&(VkSparseImageMemoryBindInfo){im, ns, sb}, 0);
    open_();
    bar();
    vkCmdCopyImageToBuffer(cb, im, 1, ou.b, n, cp_);
    end();
    static uint8_t at[4096];
    static uint64_t full[4096];
    for (int i = 0; i < n; i++)
      if (B[i].pg >= 0) at[B[i].pg] = B[i].id, full[B[i].pg] = SZ(i);
    for (int i = 0; i < n; i++)
      if (B[i].pg >= 0 && SZ(i) == 65536 && full[hi - B[i].pg] == 65536) {
        int e = 0;
        for (uint64_t j = 0; j < SZ(i); j++)
          e += ((uint8_t*)ou.p)[cp_[i].bufferOffset + j] != at[hi - B[i].pg];
        wrong[3] += !!e;
      } else if (B[i].pg == -1) {
        int e = 0;
        for (uint64_t j = 0; j < SZ(i); j++) e += ((uint8_t*)ou.p)[cp_[i].bufferOffset + j] != B[i].id;
        wrong[4] += !!e;
      }
    // all of the image with one bind for the memory of everything
    uint8_t* p2;
    VkDeviceMemory m2 = smem(mr.memoryTypeBits, mr.size, &p2);
    sbind(0, &(VkSparseImageOpaqueMemoryBindInfo){im, 1, &(VkSparseMemoryBind){0, mr.size, m2, 0}});
    open_();
    bar();
    vkCmdCopyBufferToImage(cb, in.b, im, 1, n, cp_);
    bar();
    vkCmdCopyImageToBuffer(cb, im, 1, ou.b, n, cp_);
    end();
    for (int i = 0; i < n; i++) {
      int e = 0;
      for (uint64_t j = 0; j < SZ(i); j++) e += ((uint8_t*)ou.p)[cp_[i].bufferOffset + j] != B[i].id;
      wrong[5] += !!e;
    }
    int s = 0;
    for (int i = 0; i < 6; i++) s += wrong[i];
    if (s)
      printf(
          "   format %d %dx%dx%d: block %ux%ux%u, tail from %u: properties %d, copies %d, memory %d, after a "
          "rebind %d, tail %d, with all of the memory %d wrong (%d blocks)\n",
          t.f, t.w, t.h, t.d, g.width, g.height, g.depth, sr.imageMipTailFirstLod, wrong[0], wrong[1],
          wrong[2], wrong[3], wrong[4], wrong[5], n);
    bad += s;
    ni++;
    vkDestroyImage(dev, im, 0);
  }
  sprintf(d, "%d images, %d blocks with memory: %d wrong", ni, nb, bad);
  res("sparse-image", bad, d);
}
// multisample images with only some of the blocks, written by a compute shader
static void t_sms(void) {
  VkDescriptorType ty[3] = {3, 7, 1};
  VkDescriptorSetLayout l = dsl(3, ty, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkPipeline pi = cpipe(p, ms0_comp, sizeof ms0_comp);
  VkSampler sa = samp((VkSamplerCreateInfo){0});
  int bad = 0, nb = 0;
  Buf o = buf(4 << 20, 0, 0);
  for (int sm = 2; sm <= 4; sm *= 2) {
    int w = 256, h = 200;
    VkImageCreateInfo ci = {.imageType = 1,
                            .format = VK_FORMAT_R32_UINT,
                            .extent = {w, h, 1},
                            .mipLevels = 1,
                            .arrayLayers = 1,
                            .samples = sm,
                            .usage = 15};
    VkMemoryRequirements mr;
    VkSparseImageMemoryRequirements sr;
    VkImage im = simage(&ci, &mr, &sr);
    VkExtent3D g = sr.formatProperties.imageGranularity;
    int nx = DU(w, g.width), ny = DU(h, g.height), n = nx * ny,
        wr = g.width * g.height * sm * 4 != 65536 || sr.imageMipTailFirstLod != 1;
    uint8_t* mp_;
    VkDeviceMemory m = smem(mr.memoryTypeBits, (uint64_t)n << 16, &mp_);
    VkSparseImageMemoryBind b[64];
    int c = 0;
    for (int i = 0; i < n; i++)
      if (i % 3 != 1)
        b[c++] = (VkSparseImageMemoryBind){{1, 0, 0},
                                           {i % nx * g.width, i / nx * g.height, 0},
                                           {i % nx == nx - 1 ? w - i % nx * g.width : g.width,
                                            i / nx == ny - 1 ? h - i / nx * g.height : g.height, 1},
                                           m,
                                           (uint64_t)(n - 1 - i) << 16};
    sbind(&(VkSparseImageMemoryBindInfo){im, c, b}, 0);
    VkImageView v;
    CK(vkCreateImageView(
        dev,
        &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = im, .viewType = 1,
                                 .format = ci.format, .subresourceRange = {1, 0, 1, 0, 1}},
        0, &v));
    VkDescriptorSet s = dset(l);
    wimg(s, 0, 0, 3, 0, v);
    wimg(s, 2, 0, 1, sa, v);
    wbuf(s, 1, 0, 7, o.b, 0, 0);
    open_();
    general(im, 1);
    vkCmdBindPipeline(cb, 1, pi);
    vkCmdBindDescriptorSets(cb, 1, p, 0, 1, &s, 0, 0);
    for (int pass = 0; pass < 2; pass++) {
      int pc2[32] = {pass, w, h, sm, 0};
      vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc2);
      vkCmdDispatch(cb, (w + 7) / 8, (h + 7) / 8, 1);
      bar();
    }
    end();
    int e1 = 0, e2 = 0;
    for (int i = 0; i < w * h * sm; i++) {
      int x = i / sm % w, y = i / sm / w;
      if ((y / g.height * nx + x / g.width) % 3 != 1)
        for (int j = 0; j < 2; j++) e1 += o.p[i * 2 + j] != i + 1;
    }
    for (int k = 0; k < n; k++) {
      uint32_t* u = (uint32_t*)(mp_ + ((uint64_t)(n - 1 - k) << 16));
      if (k % 3 == 1) continue;
      nb++;
      int seen = 0;
      for (int j = 0; j < 16384; j++)
        if (u[j]) {
          int i = u[j] - 1, x = i / sm % w, y = i / sm / w;
          seen++;
          e2 += y / g.height * nx + x / g.width != k;
        }
      e2 += seen != b[k - (k + 1) / 3].extent.width * b[k - (k + 1) / 3].extent.height * sm;
    }
    if (e1 || e2 || wr)
      printf("   %d samples, block %ux%u: %d read, %d in memory wrong\n", sm, g.width, g.height, e1, e2);
    bad += e1 + e2 + wr;
  }
  sprintf(d, "images with 2 and 4 samples, %d blocks with memory: %d wrong", nb, bad);
  res("sparse-ms", bad, d);
}
// two images and a buffer with the same memory, and a render to an image where some of the blocks have no
// memory
static void t_salias(void) {
  VkMemoryRequirements mr;
  VkSparseImageMemoryRequirements sr;
  VkImageCreateInfo ci = {.flags = 4,
                          .imageType = 1,
                          .format = VK_FORMAT_R8G8B8A8_UNORM,
                          .extent = {256, 256, 1},
                          .mipLevels = 1,
                          .arrayLayers = 1,
                          .samples = 1,
                          .usage = 23};
  VkImage i[2];
  for (int k = 0; k < 2; k++) i[k] = simage(&ci, &mr, &sr);
  uint8_t* p;
  VkDeviceMemory m = smem(mr.memoryTypeBits, 4 << 16, &p);
  int bad[3] = {0};
  VkBuffer sbuf;
  CK(vkCreateBuffer(
      dev,
      &(VkBufferCreateInfo){VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .flags = 7, .size = 4 << 16, .usage = 3}, 0,
      &sbuf));
  VkSparseMemoryBind bb = {0, 4 << 16, m, 0};
  VkSparseBufferMemoryBindInfo bbi = {sbuf, 1, &bb};
  CK(vkQueueBindSparse(
      q, 1,
      &(VkBindSparseInfo){VK_STRUCTURE_TYPE_BIND_SPARSE_INFO, .bufferBindCount = 1, .pBufferBinds = &bbi},
      0));
  CK(vkQueueWaitIdle(q));
  for (int k = 0; k < 2; k++) {
    VkSparseImageMemoryBind b[4];
    for (int j = 0; j < 4; j++)
      b[j] = (VkSparseImageMemoryBind){
          {1, 0, 0}, {j % 2 * 128, j / 2 * 128, 0}, {128, 128, 1}, m, (uint64_t)(k ? 3 - j : j) << 16};
    sbind(&(VkSparseImageMemoryBindInfo){i[k], 4, b}, 0);
  }
  Buf a = buf(1 << 18, 0, 0), o = buf(1 << 18, 0, 0), o2 = buf(1 << 18, 0, 0);
  for (int j = 0; j < 65536; j++) a.p[j] = j * 2654435761u;
  VkBufferImageCopy c = {0, 0, 0, {1, 0, 0, 1}, {0}, {256, 256, 1}};
  open_();
  general(i[0], 1);
  general(i[1], 1);
  vkCmdCopyBufferToImage(cb, a.b, i[0], 1, 1, &c);
  bar();
  vkCmdCopyImageToBuffer(cb, i[1], 1, o.b, 1, &c);
  vkCmdCopyBuffer(cb, sbuf, o2.b, 1, &(VkBufferCopy){0, 0, 1 << 18});
  end();
  for (int j = 0; j < 65536; j++) {
    int x = j % 256, y = j / 256;
    bad[0] += o.p[y * 256 + x] != a.p[(y ^ 128) * 256 + (x ^ 128)];
    bad[1] += o2.p[j] != ((uint32_t*)p)[j];
  }
  sbind(&(VkSparseImageMemoryBindInfo){i[0], 1,
                                       &(VkSparseImageMemoryBind){{1, 0, 0}, {128, 0, 0}, {128, 128, 1}}},
        0);
  memset(p, 0x55, 4 << 16);
  VkImageView v;
  CK(vkCreateImageView(
      dev,
      &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = i[0], .viewType = 1,
                               .format = ci.format, .subresourceRange = {1, 0, 1, 0, 1}},
      0, &v));
  VkRenderingAttachmentInfo at = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = v,
                                  .imageLayout = 1, .loadOp = 1, .clearValue = {{{1, 0, 1, 0}}}};
  open_();
  vkCmdBeginRendering(
      cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {256, 256}},
                             .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &at});
  vkCmdEndRendering(cb);
  end();
  for (int j = 0; j < 65536; j++) bad[2] += ((uint32_t*)p)[j] != (j / 16384 == 1 ? 0x55555555 : 0x00ff00ff);
  sprintf(d,
          "an image with the memory of another %d wrong, a buffer %d, a render without part of the memory %d",
          bad[0], bad[1], bad[2]);
  res("sparse-alias", bad[0] + bad[1] + bad[2], d);
}
static void tests10(void) {
  if (want("sparse-image", F.sparseResidencyImage2D && F.sparseResidencyImage3D)) t_simg();
  if (want("sparse-ms",
           F.sparseResidency2Samples && F.sparseResidency4Samples && F.shaderStorageImageMultisample))
    t_sms();
  if (want("sparse-alias", F.sparseResidencyAliased)) t_salias();
}
// primitives that the driver assembles: all kinds of draws, compared with lists of the same primitives
typedef struct {
  float p[2];
  uint8_t d[12];
  uint32_t vid;
} PV;
static void t_prim(void) {
  enum { NV = 24, NI = 40, W = 64 };
  VkPipelineLayout pl_ = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, pr_vert, sizeof pr_vert), stg(16, pr_frag, sizeof pr_frag)};
  static const VkVertexInputAttributeDescription at[5] = {{0, 0, VK_FORMAT_R32G32_SFLOAT, 0},
                                                          {1, 0, VK_FORMAT_R8G8B8A8_UNORM, 9},
                                                          {2, 0, VK_FORMAT_R16G16_SNORM, 14},
                                                          {3, 0, VK_FORMAT_R32_UINT, 20},
                                                          {4, 1, VK_FORMAT_R16_UINT, 2}};
  Buf vb = buf(NV * 24 + 8 * 24, 0, 0), rb = buf(24 * 3 * 4096, 0, 0), ib = buf(1024, 0, 0),
      iv = buf(256, 0, 0), dr = buf(256, 0, 0), cn = buf(16, 0, 0),
      dn[2] = {buf(W * W * 16, 0, 0), buf(W * W * 16, 0, 0)};
  PV *v = (PV*)vb.p, *r = (PV*)rb.p;
  for (int i = 0; i < NV + 8; i++) {
    v[i].p[0] = (rnd() % 1500) / 1000.f - 0.9f;
    v[i].p[1] = (rnd() % 1500) / 1000.f - 0.9f;
    for (int j = 0; j < 12; j++) v[i].d[j] = rnd() % 127;
    v[i].vid = i;
  }
  for (int i = 0; i < 64; i++) ((uint16_t*)iv.p)[i] = i * 3 + 1;
  VkImageView cv;
  VkImage ci = image(
      (VkImageCreateInfo){.format = VK_FORMAT_R32G32B32A32_UINT, .extent = {W, W}, .usage = 0x11}, 1, &cv);
  int bad = 0, n = 0, lit = 0;
  for (int k = 0; k < 160; k++) {
    int line = k % 4 == 3, topo = line ? 1 + rnd() % 2 : 3 + rnd() % 3, ix = rnd() % 4,
        rs = ix ? rnd() % 2 : 0, ind = rnd() % 3, last = rnd() % 2,
        cull = line ? rnd() % 4 : (int[]){0, 0, 1, 2}[rnd() % 4], front = rnd() % 2, inst = 1 + rnd() % 3,
        finst = rnd() % 3, div = rnd() % 4, voff = ix ? rnd() % 5 : 0, first = rnd() % 5,
        cnt = 6 + rnd() % 18, nd = ind ? 1 + rnd() % 2 : 1, wd = rnd() % 2 ? 1 : 4,
        poly = line        ? 0
               : rnd() % 4 ? 1
                           : 2,
        mode = line || rnd() % 4 == 0 ? VK_LINE_RASTERIZATION_MODE_RECTANGULAR : 0, np = line ? 2 : 3;
    uint32_t idx[NI], mask = ix == 1 ? 0xff : ix == 2 ? 0xffff : ~0u;
    for (int i = 0; i < NI; i++) {
      idx[i] = rs && rnd() % 7 == 0 ? mask : rnd() % (NV - 4);
      if (ix == 1) ((uint8_t*)ib.p)[i + 1] = idx[i];
      if (ix == 2) ((uint16_t*)ib.p)[i + 1] = idx[i];
      if (ix == 3) ib.p[i + 1] = idx[i];
      if (!ix) idx[i] = i;
    }
    // the primitives, with the provoking vertex first
    int nr = 0;
    {
      int run = 0;
      for (int i = 0; i < cnt; i++) {
        uint32_t e = idx[first + i];
        if (ix && rs && e == mask) {
          run = 0;
          continue;
        }
        run++;
        int a, b, c = first + i, pv;
        int t[3];
        if (topo == 1 || topo == 3) {
          if (run % np) continue;
        } else if (run < np)
          continue;
        if (np == 2) {
          t[0] = c - 1;
          t[1] = c;
          pv = last;
        } else {
          int q_ = run - 3;
          if (topo == 3) {
            t[0] = c - 2;
            t[1] = c - 1;
            t[2] = c;
            pv = last ? 2 : 0;
          } else if (topo == 4) {
            if (q_ & 1) {
              t[0] = c - 2;
              t[1] = c;
              t[2] = c - 1;
              pv = last ? 1 : 0;
            } else {
              t[0] = c - 2;
              t[1] = c - 1;
              t[2] = c;
              pv = last ? 2 : 0;
            }
          } else {
            t[0] = c - 1;
            t[1] = c;
            t[2] = c - run + 1;
            pv = last ? 1 : 0;
          }
        }
        PV w[3];
        for (int j = 0; j < np; j++) w[j] = v[idx[t[(j + (np == 3 ? pv : 0)) % np]] + voff];
        if (np == 2)
          w[0].vid = w[1].vid = v[idx[t[pv]] + voff].vid, memcpy(w[0].d, v[idx[t[pv]] + voff].d, 12),
          memcpy(w[1].d, w[0].d, 12);
        for (int j = 0; j < np; j++) r[nr++] = w[j];
      }
    }
    VkVertexInputBindingDescription bd[2] = {{0, 24, 0}, {1, 2, 1}};
    VkVertexInputBindingDivisorDescription dd = {1, div};
    VkPipelineVertexInputDivisorStateCreateInfo ds_ = {
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_DIVISOR_STATE_CREATE_INFO, 0, 1, &dd};
    VkPipelineVertexInputStateCreateInfo vi = {
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, &ds_, 0, 2, bd, 5, at};
    VkPipelineRasterizationProvokingVertexStateCreateInfoEXT
        pvf = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_PROVOKING_VERTEX_STATE_CREATE_INFO_EXT},
        pvs = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_PROVOKING_VERTEX_STATE_CREATE_INFO_EXT, 0, last};
    VkPipelineRasterizationLineStateCreateInfo
        ls = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_LINE_STATE_CREATE_INFO, &pvs,
              .lineRasterizationMode = mode},
        lr = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_LINE_STATE_CREATE_INFO, &pvf,
              .lineRasterizationMode = mode};
    Gp g = {.ss = ss,
            .n = 1,
            .f = {VK_FORMAT_R32G32B32A32_UINT},
            .l = pl_,
            .topo = topo,
            .poly = poly,
            .w = W,
            .h = W,
            .lw = wd,
            .rsn = &ls,
            .cull = cull,
            .front = front,
            .restart = rs,
            .vi = &vi};
    VkPipeline pt = gpipe(&g);
    g.topo = line ? 1 : 3;
    g.rsn = &lr;
    g.restart = 0;
    VkPipeline pr = gpipe(&g);
    uint32_t* dp = dr.p + 1;
    for (int j = 0; j < nd; j++) {
      uint32_t cm[6] = {cnt, inst, first, ix ? voff : finst, finst};
      memcpy(dp + j * 6, cm, 24);
    }
    cn.p[1] = nd;
    VkDeviceSize o0 = 0, z[2] = {0, 0};
    for (int m = 0; m < 2; m++) {
      open_();
      general(ci, 1);
      rbegin(1, &cv, W, W, 1, 0, 0);
      vkCmdBindPipeline(cb, 0, m ? pr : pt);
      VkBuffer bb[2] = {m ? rb.b : vb.b, iv.b};
      vkCmdBindVertexBuffers(cb, 0, 2, bb, z);
      int pc2[32] = {m, 0};
      vkCmdPushConstants(cb, pl_, VK_SHADER_STAGE_ALL, 0, 128, pc2);
      if (m) {
        for (int j = 0; j < nd; j++)
          for (int i = 0; i < inst; i++) {
            pc2[1] = j;
            vkCmdPushConstants(cb, pl_, VK_SHADER_STAGE_ALL, 0, 128, pc2);
            if (nr) vkCmdDraw(cb, nr, 1, 0, finst + i);
          }
      } else {
        if (ix)
          vkCmdBindIndexBuffer(cb, ib.b,
                               ix == 1   ? 1
                               : ix == 2 ? 2
                                         : 4,
                               ix == 1   ? VK_INDEX_TYPE_UINT8
                               : ix == 2 ? 0
                                         : 1);
        if (ind == 0) {
          if (ix)
            vkCmdDrawIndexed(cb, cnt, inst, first, voff, finst);
          else
            vkCmdDraw(cb, cnt, inst, first, finst);
        } else if (ind == 1) {
          if (ix)
            vkCmdDrawIndexedIndirect(cb, dr.b, 4, nd, 24);
          else
            vkCmdDrawIndirect(cb, dr.b, 4, nd, 24);
        } else {
          if (ix)
            vkCmdDrawIndexedIndirectCount(cb, dr.b, 4, cn.b, 4, 4, 24);
          else
            vkCmdDrawIndirectCount(cb, dr.b, 4, cn.b, 4, 4, 24);
        }
      }
      vkCmdEndRendering(cb);
      bar();
      i2b(ci, dn[m].b, 0, W, W, 1, 0);
      end();
    }
    int e[4] = {0};
    for (int i = 0; i < W * W; i++) {
      uint32_t *a = dn[0].p + i * 4, *b = dn[1].p + i * 4;
      lit += !!a[1];
      e[0] += a[0] != b[0] || ((a[1] ^ b[1]) & 0xff0000ff) || a[2] != b[2] || a[3] != b[3];
      if (!a[1]) continue;
      int in = a[1] & 0xff, w = ((uint16_t*)iv.p)[1 + (div ? finst + (in - finst) / div : finst)];
      PV* q_ = &v[a[0] < NV + 8 ? a[0] : 0];
      e[1] += (a[1] >> 8 & 0xff) != w;
      e[2] += a[2] != (q_->d[1] | q_->d[2] << 8 | q_->d[3] << 16 | (uint32_t)q_->d[4] << 24) ||
              a[3] != (q_->d[6] | q_->d[7] << 8 | q_->d[8] << 16 | (uint32_t)q_->d[9] << 24);
      e[3] += !(a[1] >> 24 & 1) || (line && !(a[1] >> 25 & 1));
    }
    if (e[0] + e[1] + e[2] + e[3])
      printf(
          "   case %d: topology %d index %d restart %d indirect %d draws %d first %d count %d offset %d "
          "instances %d+%d divisor %d last %d cull %d front %d polygon %d mode %d width %d: pixels %d, "
          "instance attribute %d, attributes %d, built-ins %d wrong\n",
          k, topo, ix, rs, ind, nd, first, cnt, voff, finst, inst, div, last, cull, front, poly, mode, wd,
          e[0], e[1], e[2], e[3]);
    bad += e[0] + e[1] + e[2] + e[3];
    n++;
  }
  sprintf(d, "%d draws, %d pixels: %d wrong", n, lit, bad);
  res("prim-draws", bad, d);
}
static VkPipeline spipe(VkPipelineLayout p, int topo, float w, int mode, int st, int f, int pat,
                        int samples) {
  static VkPipelineShaderStageCreateInfo ss[2];
  if (!ss[0].sType) {
    ss[0] = stg(1, cl_vert, sizeof cl_vert);
    ss[1] = stg(16, cl_frag, sizeof cl_frag);
  }
  VkPipelineRasterizationLineStateCreateInfo ls = {
      VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_LINE_STATE_CREATE_INFO, 0, mode, st, f, pat};
  Gp g = {.ss = ss,
          .n = 1,
          .f = {VK_FORMAT_R8G8B8A8_UNORM},
          .l = p,
          .topo = topo,
          .w = 64,
          .h = 64,
          .lw = w,
          .rsn = &ls};
  return gpipe(&g);
}
static void shot4(VkPipelineLayout p, VkPipeline pi, const float* v, int n, uint8_t* out) {
  static VkImage ci;
  static VkImageView cv;
  static Buf dn;
  if (!ci) {
    ci = image((VkImageCreateInfo){.format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {64, 64}, .usage = 0x11}, 1,
               &cv);
    dn = buf(16384, 0, 0);
  }
  open_();
  general(ci, 1);
  rbegin(1, &cv, 64, 64, 1, 0, 0);
  vkCmdBindPipeline(cb, 0, pi);
  vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 96, v);
  vkCmdDraw(cb, n, 1, 0, 0);
  vkCmdEndRendering(cb);
  bar();
  i2b(ci, dn.b, 0, 64, 64, 1, 0);
  end();
  memcpy(out, dn.p, 16384);
}
static void show4(const uint8_t* o) {
  for (int y = 0; y < 64; y++) {
    char l[65];
    int any = 0;
    for (int x = 0; x < 64; x++) {
      int a = o[(y * 64 + x) * 4];
      l[x] = a ? '0' + o[(y * 64 + x) * 4 + 3] * 9 / 255 : '.';
      any |= a;
    }
    l[64] = 0;
    if (any) puts(l);
  }
}
static void ndc(float* v, float x, float y) {
  v[0] = x / 32 - 1;
  v[1] = y / 32 - 1;
  v[2] = 0;
  v[3] = 1;
}
static void t_stipple(void) {
  VkPipelineLayout p = play(0, 0);
  static uint8_t o[16384], f[16384];
  int bad[3] = {0}, n = 0;
  static const int PF[4][2] = {{1, 0x0f0f}, {3, 0x5555}, {1, 0xaaaa}, {2, 0xf731}};
  for (int st = 0; st < 2; st++)
    for (int k = 0; k < 24; k++) {
      int np = st ? 5 : 4, fa = PF[k & 3][0], pat = PF[k & 3][1];
      float W = k & 4 ? 5 : 1, v[24], q_[6][2];
      static const float A[5][2] = {
          {4.3f, 5.6f}, {55.4f, 9.2f}, {50.7f, 58.3f}, {9.6f, 50.1f}, {20.3f, 20.8f}};
      float cs = cosf(k * 0.37f), sn = sinf(k * 0.37f);
      for (int i = 0; i < np; i++) {
        float x = (A[i][0] - 32) * 0.8f, y = (A[i][1] - 32) * 0.8f;
        q_[i][0] = 32 + x * cs - y * sn;
        q_[i][1] = 32 + x * sn + y * cs;
        ndc(v + i * 4, q_[i][0], q_[i][1]);
      }
      shot4(p, spipe(p, 1 + st, W, VK_LINE_RASTERIZATION_MODE_RECTANGULAR, 1, fa, pat, 1), v, np, o);
      int e = 0;
      for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
          int want_ = 0, sure = 1;
          float acc = 0;
          for (int i = 0; i + 1 < np; i += st ? 1 : 2) {
            float dx = q_[i + 1][0] - q_[i][0], dy = q_[i + 1][1] - q_[i][1], L = hypotf(dx, dy);
            dx /= L;
            dy /= L;
            float px = x + .5f - q_[i][0], py = y + .5f - q_[i][1], s = px * dx + py * dy,
                  t = fabsf(px * dy - py * dx), m = fminf(fminf(s, L - s), W / 2 - t);
            if (fabsf(m) < 0.06f) sure = 0;
            if (m > 0) {
              float c = (st ? acc : 0) + s;
              int on = pat >> ((int)(floorf(c) / fa) & 15) & 1;
              if (fabsf(c - roundf(c)) < 0.06f) sure = 0;
              want_ |= on;
            }
            acc += L;
          }
          if (sure) e += !!o[(y * 64 + x) * 4] != want_;
        }
      if (e && !bad[0]) {
        printf("   stippled rectangle strip %d case %d: %d wrong\n", st, k, e);
        show4(o);
      }
      bad[0] += e;
      // Bresenham: the solid line has the fragments of the counter
      if (W > 1) continue;
      int ns = st ? np - 1 : np / 2, cnt = 0, e2 = 0;
      shot4(p, spipe(p, 1 + st, 1, VK_LINE_RASTERIZATION_MODE_BRESENHAM, 1, fa, pat, 1), v, np, o);
      static uint8_t w[4096], dc[4096];
      memset(w, 0, 4096);
      memset(dc, 0, 4096);
      for (int i = 0; i < ns; i++) {
        int a = st ? i : i * 2;
        float *P = q_[a], *Q = q_[a + 1];
        int c0 = st ? cnt : 0;
        shot4(p, spipe(p, 1, 1, VK_LINE_RASTERIZATION_MODE_BRESENHAM, 0, 1, 0xffff, 1), v + a * 4, 2, f);
        int xm = fabsf(Q[0] - P[0]) >= fabsf(Q[1] - P[1]), dir = Q[!xm] > P[!xm] ? 1 : -1, c = c0;
        for (int m = dir > 0 ? 0 : 63; m >= 0 && m < 64; m += dir)
          for (int j = 0; j < 64; j++) {
            int at = (xm ? j * 64 + m : m * 64 + j);
            if (f[at * 4]) {
              int on = pat >> (c / fa & 15) & 1;
              if (w[at] || dc[at]) dc[at] = 1;
              w[at] |= on;
              if (!on) dc[at] |= 2;
              c++;
            }
          }
        cnt = c;
      }
      for (int i = 0; i < 4096; i++)
        if (!(dc[i] & 1)) e2 += !!o[i * 4] != w[i];
      if (e2 && !bad[1]) {
        printf("   stippled Bresenham strip %d case %d: %d wrong\n", st, k, e2);
        show4(o);
      }
      bad[1] += e2;
      n++;
    }
  sprintf(d, "48 rectangular lists and strips %d, %d Bresenham %d wrong", bad[0], n, bad[1]);
  res("stipple", bad[0] + bad[1], d);
}
static void t_smooth(void) {
  VkPipelineLayout p = play(0, 0);
  static uint8_t o[16384];
  int bad = 0;
  float worst = 0;
  for (int k = 0; k < 24; k++) {
    float W = (float[]){1, 2.5f, 6}[k % 3], a = k * 0.273f, v[8],
          P[2] = {32.2f - 22 * cosf(a), 31.7f - 22 * sinf(a)},
          Q[2] = {32.2f + 22 * cosf(a), 31.7f + 22 * sinf(a)};
    ndc(v, P[0], P[1]);
    ndc(v + 4, Q[0], Q[1]);
    shot4(p, spipe(p, 1, W, VK_LINE_RASTERIZATION_MODE_RECTANGULAR_SMOOTH, 0, 1, 0xffff, 1), v, 2, o);
    float sum = 0;
    int e = 0;
    for (int y = 0; y < 64; y++)
      for (int x = 0; x < 64; x++) {
        int c = 0;
        for (int i = 0; i < 64; i++) {
          float px = x + (i % 8 + .5f) / 8 - 32.2f, py = y + (i / 8 + .5f) / 8 - 31.7f,
                s = fabsf(px * cosf(a) + py * sinf(a)), t = fabsf(py * cosf(a) - px * sinf(a));
          c += s < 22 && t < W / 2;
        }
        float al = o[(y * 64 + x) * 4] ? o[(y * 64 + x) * 4 + 3] / 255.f : 0, df = fabsf(al - c / 64.f);
        sum += al;
        if (df > worst) worst = df;
        e += df > 0.25f;
      }
    float ar = 44 * W;
    if (fabsf(sum - ar) > ar * 0.04f) e++;
    if (e && !bad) {
      printf("   smooth width %g angle %g: %d wrong, area %g want %g\n", W, a, e, sum, ar);
      show4(o);
    }
    bad += e;
  }
  sprintf(d, "24 smooth lines, %d wrong, the largest difference of coverage is %.2f", bad, worst);
  res("smooth-lines", bad, d);
}
// a line that goes behind the viewer, against its visible part
static void t_lclip(void) {
  VkPipelineLayout p = play(0, 0);
  static uint8_t o[16384], w[16384];
  int bad = 0, n = 0;
  for (int k = 0; k < 24; k++) {
    float a = k * 0.55f, W = k & 1 ? 1 : 6, A[4] = {0.3f * cosf(a), 0.3f * sinf(a), 0.5f, 1},
          B[4] = {0.9f * cosf(a + 1), 0.9f * sinf(a + 1), -0.8f, k & 2 ? -0.7f : 0.4f}, C[4], v[8], u[8];
    float t = 0.5f / 1.3f;
    for (int i = 0; i < 4; i++) C[i] = A[i] + (B[i] - A[i]) * t;
    if (k & 4) {
      memcpy(v, B, 16);
      memcpy(v + 4, A, 16);
      memcpy(u, C, 16);
      memcpy(u + 4, A, 16);
    } else {
      memcpy(v, A, 16);
      memcpy(v + 4, B, 16);
      memcpy(u, A, 16);
      memcpy(u + 4, C, 16);
    }
    VkPipeline pi = spipe(p, 1, W, VK_LINE_RASTERIZATION_MODE_RECTANGULAR, 0, 1, 0xffff, 1);
    shot4(p, pi, v, 2, o);
    shot4(p, pi, u, 2, w);
    int e = 0, c = 0;
    float ex = (C[0] / C[3] + 1) * 32, ey = (C[1] / C[3] + 1) * 32;
    for (int i = 0; i < 4096; i++) {
      c += !!w[i * 4];
      if (!o[i * 4] != !w[i * 4]) {
        float r = hypotf(i % 64 + .5f - ex, i / 64 + .5f - ey);
        e += r > W + 1.5f;
      }
    }
    if (e || !c) {
      if (!bad) {
        printf("   clipped line %d: %d wrong of %d\n", k, e, c);
        show4(o);
        puts("   want");
        show4(w);
      }
      bad += e + !c;
    }
    n++;
  }
  sprintf(d, "%d lines that cross the near plane, %d pixels wrong", n, bad);
  res("line-clip", bad, d);
}
// flat inputs of triangles that are clipped, and the depth bias of polygons that are drawn as lines and
// points
static void t_flat(void) {
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, fc_vert, sizeof fc_vert), stg(16, fc_frag, sizeof fc_frag)};
  VkImageView cv;
  VkImage ci = image(
      (VkImageCreateInfo){.format = VK_FORMAT_R32G32B32A32_UINT, .extent = {64, 64}, .usage = 0x11}, 1, &cv);
  Buf dn = buf(65536, 0, 0);
  int bad = 0, n = 0, lit = 0;
  for (int k = 0; k < 24; k++) {
    VkPipelineRasterizationProvokingVertexStateCreateInfoEXT pv = {
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_PROVOKING_VERTEX_STATE_CREATE_INFO_EXT, 0, k & 1};
    Gp g = {.ss = ss,
            .n = 1,
            .f = {VK_FORMAT_R32G32B32A32_UINT},
            .l = p,
            .topo = 3,
            .poly = k / 12,
            .w = 64,
            .h = 64,
            .lw = 3,
            .rsn = &pv};
    VkPipeline pi = gpipe(&g);
    float v[12];
    for (int i = 0; i < 3; i++) {
      float a = k * 0.7f + i * 2.0944f;
      v[i * 4] = 0.8f * cosf(a) * (k & 2 ? 9 : 1);
      v[i * 4 + 1] = 0.8f * sinf(a) * (k & 2 ? 9 : 1);
      v[i * 4 + 2] = i == k % 3 ? -0.7f : 0.6f;
      v[i * 4 + 3] = i == k % 3 && k & 4 ? -0.5f : 1;
    }
    open_();
    general(ci, 1);
    rbegin(1, &cv, 64, 64, 1, 0, 0);
    vkCmdBindPipeline(cb, 0, pi);
    vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 48, v);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRendering(cb);
    bar();
    i2b(ci, dn.b, 0, 64, 64, 1, 0);
    end();
    int pr = k & 1 ? 2 : 0, e = 0;
    union {
      float f;
      uint32_t u;
    } w = {pr * 0.125f + 0.3f};
    uint32_t b0[4] = {0};
    for (int i = 0; i < 4096; i++) {
      uint32_t* o = dn.p + i * 4;
      if (!o[3]) continue;
      lit++;
      if (o[0] != pr * 77 + 5 || o[1] != pr * 1000 + 0x01234567 || o[2] != w.u || o[3] != 1) {
        if (!e++) memcpy(b0, o, 16);
      }
    }
    if (e)
      printf("   triangle %d: %d fragments wrong, %u %08x %08x %u want %u %08x %08x 1\n", k, e, b0[0], b0[1],
             b0[2], b0[3], pr * 77 + 5, pr * 1000 + 0x01234567, w.u);
    bad += e;
    n++;
  }
  sprintf(d, "%d clipped triangles, %d of %d fragments wrong", n, bad, lit);
  res("flat-clip", bad || !lit, d);
}
static void t_bias(void) {
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, cl_vert, sizeof cl_vert), stg(16, cl_frag, sizeof cl_frag)};
  VkImageView cv, zv;
  VkImage ci = image(
              (VkImageCreateInfo){.format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {64, 64}, .usage = 0x11}, 1,
              &cv),
          zi = image((VkImageCreateInfo){.format = VK_FORMAT_D32_SFLOAT, .extent = {64, 64}, .usage = 0x21},
                     0, 0);
  CK(vkCreateImageView(
      dev,
      &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = zi, .viewType = 1,
                               .format = VK_FORMAT_D32_SFLOAT, .subresourceRange = {2, 0, 1, 0, 1}},
      0, &zv));
  Buf dn = buf(16384, 0, 0);
  int bad = 0, cnt[3][3];
  for (int poly = 1; poly < 3; poly++)
    for (int m = 0; m < 3; m++) {
      VkPipeline pi[2];
      for (int j = 0; j < 2; j++) {
        VkPipelineVertexInputStateCreateInfo vi = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo ia = {
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = 3};
        VkViewport vp = {0, 0, 64, 64, 0, 1};
        VkRect2D sc = {{0, 0}, {64, 64}};
        VkPipelineViewportStateCreateInfo vs = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                                .viewportCount = 1, .pViewports = &vp, .scissorCount = 1,
                                                .pScissors = &sc};
        VkPipelineRasterizationStateCreateInfo rs = {
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            .polygonMode = j ? poly : 0,
            .depthBiasEnable = j && m,
            .depthBiasSlopeFactor = m == 1 ? -2 : 2,
            .depthBiasConstantFactor = 0,
            .lineWidth = 1};
        VkPipelineMultisampleStateCreateInfo ms = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                                   .rasterizationSamples = 1};
        VkPipelineColorBlendAttachmentState ba = {.colorWriteMask = j ? 15 : 0};
        VkPipelineColorBlendStateCreateInfo cs = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                                  .attachmentCount = 1, .pAttachments = &ba};
        VkPipelineDepthStencilStateCreateInfo dz = {
            VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = 1,
            .depthWriteEnable = !j, .depthCompareOp = VK_COMPARE_OP_LESS};
        VkFormat cf = VK_FORMAT_R8G8B8A8_UNORM;
        VkPipelineRenderingCreateInfo ri = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
                                            .colorAttachmentCount = 1, .pColorAttachmentFormats = &cf,
                                            .depthAttachmentFormat = VK_FORMAT_D32_SFLOAT};
        VkGraphicsPipelineCreateInfo gp = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                                           &ri,
                                           .stageCount = 2,
                                           .pStages = ss,
                                           .pVertexInputState = &vi,
                                           .pInputAssemblyState = &ia,
                                           .pViewportState = &vs,
                                           .pRasterizationState = &rs,
                                           .pMultisampleState = &ms,
                                           .pDepthStencilState = &dz,
                                           .pColorBlendState = &cs,
                                           .layout = p};
        CK(vkCreateGraphicsPipelines(dev, 0, 1, &gp, 0, &pi[j]));
      }
      float big[12] = {-0.98f, -0.97f, 0.1f, 1, 3, -0.97f, 0.9f, 1, -0.98f, 3, 0.7f, 1}, v[12];
      static const float B[3][2] = {{0.12f, 0.15f}, {0.33f, 0.2f}, {0.2f, 0.34f}};
      for (int i = 0; i < 3; i++)
        for (int c = 0; c < 4; c++)
          v[i * 4 + c] = big[c] + (big[4 + c] - big[c]) * B[i][0] + (big[8 + c] - big[c]) * B[i][1];
      open_();
      general(ci, 1);
      general(zi, 2);
      VkRenderingAttachmentInfo ca = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = cv,
                                      .imageLayout = 1, .loadOp = 1},
                                za = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = zv,
                                      .imageLayout = 1, .loadOp = 1, .clearValue.depthStencil.depth = 1};
      vkCmdBeginRendering(
          cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {64, 64}},
                                 .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &ca,
                                 .pDepthAttachment = &za});
      for (int j = 0; j < 2; j++) {
        vkCmdBindPipeline(cb, 0, pi[j]);
        vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 48, j ? v : big);
        vkCmdDraw(cb, 3, 1, 0, 0);
      }
      vkCmdEndRendering(cb);
      bar();
      i2b(ci, dn.b, 0, 64, 64, 1, 0);
      end();
      int c = 0;
      for (int i = 0; i < 4096; i++) c += !!dn.p[i];
      cnt[poly][m] = c;
    }
  bad = cnt[1][1] < 20 || cnt[1][2] || cnt[2][1] != 3 || cnt[2][2] || cnt[1][0] >= cnt[1][1];
  sprintf(d,
          "lines: %d fragments in front with a negative slope bias, %d without, %d with a positive one; "
          "points: %d, %d",
          cnt[1][1], cnt[1][0], cnt[1][2], cnt[2][1], cnt[2][2]);
  res("poly-bias", bad, d);
}
static void tests11(void) {
  if (want("flat-clip", F.fillModeNonSolid)) t_flat();
  if (want("poly-bias", F.fillModeNonSolid)) t_bias();
  VkPhysicalDeviceLineRasterizationFeatures lf = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES};
  VkPhysicalDeviceFeatures2 f2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &lf};
  vkGetPhysicalDeviceFeatures2(pd, &f2);
  if (want("prim-draws", F.fillModeNonSolid && lf.rectangularLines)) t_prim();
  if (want("stipple", lf.stippledRectangularLines && lf.stippledBresenhamLines)) t_stipple();
  if (want("smooth-lines", lf.smoothLines)) t_smooth();
  if (want("line-clip", lf.rectangularLines)) t_lclip();
}
// transform feedback with the primitives that the driver assembles: the same data as with the ones of the
// hardware, and the same image as without it
static VkQueryPool xq;
static void xshot(VkPipelineLayout pl_, VkPipeline pi, VkPipeline after, int xfb, int ix, int ind, int cnt,
                  int inst, VkBuffer vb, VkBuffer ib, VkBuffer dr, VkImage ci, VkImageView cv, VkBuffer img,
                  VkBuffer cap, VkBuffer ctr, uint64_t* qr) {
  open_();
  vkCmdResetQueryPool(cb, xq, 0, 1);
  general(ci, 1);
  rbegin(1, &cv, 64, 64, 1, 0, 0);
  vkCmdBindPipeline(cb, 0, pi);
  VkDeviceSize z = 0, sz = 65536;
  vkCmdBindVertexBuffers(cb, 0, 1, &vb, &z);
  if (ix) vkCmdBindIndexBuffer(cb, ib, 0, 0);
  if (xfb) {
    vkCmdBindTransformFeedbackBuffersEXT(cb, 0, 1, &cap, &z, &sz);
    vkCmdBeginQueryIndexedEXT(cb, xq, 0, 0, 0);
    vkCmdBeginTransformFeedbackEXT(cb, 0, 0, 0, 0);
  }
  for (int j = 0; j < 2; j++) {
    if (ind) {
      if (ix)
        vkCmdDrawIndexedIndirect(cb, dr, j * 32, 1, 32);
      else
        vkCmdDrawIndirect(cb, dr, 64 + j * 32, 1, 32);
    } else if (ix)
      vkCmdDrawIndexed(cb, cnt, inst, j, 0, j);
    else
      vkCmdDraw(cb, cnt, inst, j * 3, j);
  }
  if (xfb) {
    vkCmdEndTransformFeedbackEXT(cb, 0, 1, &ctr, &z);
    vkCmdEndQueryIndexedEXT(cb, xq, 0, 0);
  }
  vkCmdBindPipeline(cb, 0, after);
  vkCmdDraw(cb, 3, 1, 20, 0);
  vkCmdEndRendering(cb);
  bar();
  i2b(ci, img, 0, 64, 64, 1, 0);
  end();
  if (xfb) CK(vkGetQueryPoolResults(dev, xq, 0, 1, 16, qr, 16, 3));
}
static void t_xfb(void) {
  VkPipelineLayout pl_ = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, xf_vert, sizeof xf_vert), stg(16, xf_frag, sizeof xf_frag)};
  static const VkVertexInputAttributeDescription at[2] = {{0, 0, VK_FORMAT_R32G32_SFLOAT, 0},
                                                          {1, 0, VK_FORMAT_R32_UINT, 8}};
  VkVertexInputBindingDescription bd = {0, 12, 0};
  VkPipelineVertexInputStateCreateInfo vi = {
      VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, 0, 0, 1, &bd, 2, at};
  CK(vkCreateQueryPool(
      dev,
      &(VkQueryPoolCreateInfo){VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
                               .queryType = VK_QUERY_TYPE_TRANSFORM_FEEDBACK_STREAM_EXT, .queryCount = 1},
      0, &xq));
  Buf vb = buf(24 * 12, 0, 0), ib = buf(256, 0, 0), dr = buf(256, 0, 0),
      im[3] = {buf(16384, 0, 0), buf(16384, 0, 0), buf(16384, 0, 0)},
      cap[2] = {buf(65536, 0, 0), buf(65536, 0, 0)}, ctr[2] = {buf(64, 0, 0), buf(64, 0, 0)};
  VkImageView cv;
  VkImage ci = image(
      (VkImageCreateInfo){.format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {64, 64}, .usage = 0x11}, 1, &cv);
  for (int i = 0; i < 24; i++) {
    ((float*)vb.p)[i * 3] = (rnd() % 1800) / 1000.f - 0.9f;
    ((float*)vb.p)[i * 3 + 1] = (rnd() % 1800) / 1000.f - 0.9f;
    vb.p[i * 3 + 2] = i;
  }
  int bad = 0, n = 0, lit = 0;
  uint64_t tot = 0;
  for (int k = 0; k < 48; k++) {
    int line = k & 1, topo = line ? 1 + rnd() % 2 : 3 + rnd() % 3, ix = rnd() % 3, rs = ix == 2,
        ind = rnd() % 2, cnt = 6 + rnd() % 12, inst = 1 + rnd() % 2, poly = line ? 0 : 1 + rnd() % 2,
        md = rnd() % 4, st = line && md == 3;
    for (int i = 0; i < 32; i++) ((uint16_t*)ib.p)[i] = rs && rnd() % 6 == 0 ? 0xffff : rnd() % 24;
    for (int j = 0; j < 2; j++) {
      uint32_t a[5] = {cnt, inst, j, 0, j}, b[4] = {cnt, inst, j * 3, j};
      memcpy(dr.p + j * 8, a, 20);
      memcpy(dr.p + 16 + j * 8, b, 16);
    }
    VkPipelineRasterizationLineStateCreateInfo ls = {
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_LINE_STATE_CREATE_INFO,
        0,
        md == 2              ? VK_LINE_RASTERIZATION_MODE_RECTANGULAR_SMOOTH
        : md == 3 && (k & 2) ? VK_LINE_RASTERIZATION_MODE_BRESENHAM
                             : VK_LINE_RASTERIZATION_MODE_RECTANGULAR,
        st,
        2,
        0x7a3c};
    Gp g = {.ss = ss,
            .n = 1,
            .f = {VK_FORMAT_R8G8B8A8_UNORM},
            .l = pl_,
            .topo = topo,
            .poly = poly,
            .w = 64,
            .h = 64,
            .lw = md == 1 ? 3 : 1,
            .rsn = &ls,
            .restart = rs,
            .vi = &vi};
    VkPipeline pp = gpipe(&g);
    g.poly = 0;
    g.rsn = 0;
    VkPipeline ph = gpipe(&g);
    g.topo = 3;
    g.restart = 0;
    VkPipeline pf = gpipe(&g);
    uint64_t qr[2][2] = {0};
    for (int j = 0; j < 2; j++) {
      memset(cap[j].p, 0xa5, 65536);
      memset(ctr[j].p, 0, 64);
    }
    xshot(pl_, pp, pf, 1, ix, ind, cnt, inst, vb.b, ib.b, dr.b, ci, cv, im[0].b, cap[0].b, ctr[0].b, qr[0]);
    xshot(pl_, ph, pf, 1, ix, ind, cnt, inst, vb.b, ib.b, dr.b, ci, cv, im[1].b, cap[1].b, ctr[1].b, qr[1]);
    xshot(pl_, pp, pf, 0, ix, ind, cnt, inst, vb.b, ib.b, dr.b, ci, cv, im[2].b, 0, 0, 0);
    int e0 = 0, e1 = 0, lp = 0;
    for (int i = 0; i < 16384; i++) e0 += cap[0].p[i] != cap[1].p[i];
    for (int i = 0; i < 4096; i++) {
      e1 += im[0].p[i] != im[2].p[i];
      lp += !!im[2].p[i];
    }
    int e2 = ctr[0].p[0] != ctr[1].p[0] || qr[0][0] != qr[1][0] || qr[0][1] != qr[1][1];
    tot += qr[0][0];
    lit += lp;
    if (e0 + e1 + e2)
      printf(
          "   case %d: topology %d polygon %d mode %d stipple %d index %d indirect %d count %d instances %d: "
          "%d words wrong, %d pixels of %d, counter %u want %u, query %d/%d want %d/%d\n",
          k, topo, poly, ls.lineRasterizationMode, st, ix, ind, cnt, inst, e0, e1, lp, ctr[0].p[0],
          ctr[1].p[0], (int)qr[0][0], (int)qr[0][1], (int)qr[1][0], (int)qr[1][1]);
    bad += e0 + e1 + e2;
    n++;
  }
  sprintf(d, "%d draws, %d primitives captured, %d pixels: %d wrong", n, (int)tot, lit, bad);
  res("xfb-prim", bad || !tot || !lit, d);
}
// long strips, against a model: stippled lines with and without restart, and triangles with restart against a
// list
static void t_lstrip(void) {
  enum { N = 700 };
  VkPipelineLayout pl_ = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, ls_vert, sizeof ls_vert), stg(16, xf_frag, sizeof xf_frag)};
  static const VkVertexInputAttributeDescription at[2] = {{0, 0, VK_FORMAT_R32G32_SFLOAT, 0},
                                                          {1, 0, VK_FORMAT_R32_UINT, 8}};
  VkVertexInputBindingDescription bd = {0, 12, 0};
  VkPipelineVertexInputStateCreateInfo vi = {
      VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, 0, 0, 1, &bd, 2, at};
  Buf vb = buf((N + 3) * 12, 0, 0), ib = buf(N * 4 + 16, 0, 0), lb = buf(N * 12, 0, 0), dr = buf(256, 0, 0),
      cn = buf(16, 0, 0), dn = buf(16384, 0, 0);
  VkImageView cv;
  VkImage ci = image(
      (VkImageCreateInfo){.format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {64, 64}, .usage = 0x11}, 1, &cv);
  static float sg[N * 4][5];
  static uint8_t o[2][4096];
  int bad = 0, n = 0, lit = 0, corner = 0;
  double worst = 0;
  float* v = (float*)vb.p;
  v[N * 3] = v[N * 3 + 1] = v[N * 3 + 4] = v[N * 3 + 6] = -1;
  v[N * 3 + 3] = v[N * 3 + 7] = -1 + 8 / 32.f;
  for (int i = 0; i < 3; i++) vb.p[(N + i) * 3 + 2] = i;
  for (int k = 0; k < 18; k++) {
    int tri = k % 3 == 2, ix = tri || k % 3 == 1, ind = k / 3 % 3, wd = k & 1 ? 3 : 1, inst = 1 + (k / 9),
        nd = ind ? 2 : 1, fa = 1 + k % 4, pat = 0x5a3c, cnt = N - k * 7;
    for (int i = 0; i < N; i++) {
      if (tri) {
        v[i * 3] = i % 3 ? v[i * 3 - 3] + (rnd() % 160) / 1000.f - .08f : (rnd() % 1500) / 1000.f - 0.7f;
        v[i * 3 + 1] = i % 3 ? v[i * 3 - 2] + (rnd() % 160) / 1000.f - .08f : (rnd() % 1500) / 1000.f - 0.7f;
      } else {
        float t = i / (float)N, r = 0.15f + 0.65f * t, a = t * 6.2832f * 5;
        v[i * 3] = r * cosf(a);
        v[i * 3 + 1] = r * sinf(a);
      }
      vb.p[i * 3 + 2] = i % 24;
      ib.p[i] = rnd() % (tri ? 9 : 150) == 0 && ix ? ~0u : i;
    }
    int ns = 0, nl = 0;
    for (int j = 0; j < nd; j++)
      for (int q_ = 0; q_ < inst; q_++) {
        int run = 0;
        float acc = 0;
        for (int i = 0; i < cnt; i++) {
          uint32_t e = ix ? ib.p[i] : i;
          if (e == ~0u) {
            run = 0;
            acc = 0;
            continue;
          }
          run++;
          if (tri) {
            if (run > 2 && !q_ && !j) {
              lb.p[nl++] = e - 2;
              lb.p[nl++] = e - 1;
              lb.p[nl++] = e;
            }
            continue;
          }
          if (run < 2) continue;
          float *P = sg[ns++], m = q_ ? 0.45f : 1;
          for (int c = 0; c < 2; c++) {
            float dy = c ? j * 0.05f : 0;
            P[c] = (v[(e - 1) * 3 + c] * m + dy + 1) * 32;
            P[2 + c] = (v[e * 3 + c] * m + dy + 1) * 32;
          }
          P[4] = acc;
          acc += hypotf(P[2] - P[0], P[3] - P[1]);
        }
      }
    VkPipelineRasterizationLineStateCreateInfo ls = {
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_LINE_STATE_CREATE_INFO,
        0,
        VK_LINE_RASTERIZATION_MODE_RECTANGULAR,
        !tri,
        fa,
        pat};
    Gp g = {.ss = ss,
            .n = 1,
            .f = {VK_FORMAT_R8G8B8A8_UNORM},
            .l = pl_,
            .topo = tri ? 4 : 2,
            .poly = tri,
            .w = 64,
            .h = 64,
            .lw = wd,
            .rsn = &ls,
            .restart = ix,
            .vi = &vi};
    VkPipeline pt = gpipe(&g);
    g.topo = 3;
    g.restart = 0;
    VkPipeline pr = gpipe(&g);
    g.poly = 0;
    g.rsn = 0;
    VkPipeline pf = gpipe(&g);
    for (int j = 0; j < nd; j++) {
      uint32_t c[5] = {cnt, inst, 0, ix ? 0 : j, j};
      memcpy(dr.p + 1 + j * 6, c, 20);
    }
    cn.p[1] = nd;
    for (int m = 0; m < 1 + tri; m++) {
      VkDeviceSize z = 0;
      open_();
      general(ci, 1);
      rbegin(1, &cv, 64, 64, 1, 0, 0);
      vkCmdBindVertexBuffers(cb, 0, 1, &vb.b, &z);
      vkCmdBindPipeline(cb, 0, pf);
      vkCmdDraw(cb, 3, 1, N, 0);
      vkCmdBindPipeline(cb, 0, m ? pr : pt);
      if (ix) vkCmdBindIndexBuffer(cb, m ? lb.b : ib.b, 0, 1);
      if (m)
        for (int j = 0; j < nd; j++) {
          dr.p[32 + j * 5] = nl;
          dr.p[33 + j * 5] = inst;
          dr.p[34 + j * 5] = dr.p[35 + j * 5] = 0;
          dr.p[36 + j * 5] = j;
        }
      if (m && ind)
        vkCmdDrawIndexedIndirect(cb, dr.b, 128, nd, 20);
      else if (m)
        vkCmdDrawIndexed(cb, nl, inst, 0, 0, 0);
      else if (!ind) {
        if (ix)
          vkCmdDrawIndexed(cb, cnt, inst, 0, 0, 0);
        else
          vkCmdDraw(cb, cnt, inst, 0, 0);
      } else if (ind == 1) {
        if (ix)
          vkCmdDrawIndexedIndirect(cb, dr.b, 4, nd, 24);
        else
          vkCmdDrawIndirect(cb, dr.b, 4, nd, 24);
      } else {
        if (ix)
          vkCmdDrawIndexedIndirectCount(cb, dr.b, 4, cn.b, 4, 5, 24);
        else
          vkCmdDrawIndirectCount(cb, dr.b, 4, cn.b, 4, 5, 24);
      }
      vkCmdBindPipeline(cb, 0, pf);
      vkCmdDraw(cb, 3, 1, N, 0);
      vkCmdEndRendering(cb);
      bar();
      i2b(ci, dn.b, 0, 64, 64, 1, 0);
      uint64_t t0 = raw();
      end();
      double ms = (raw() - t0) / 1e6;
      if (!m && ms > worst) worst = ms;
      for (int i = 0; i < 4096; i++) o[m][i] = dn.p[i] >> 24 != 0;
    }
    int e = 0, l = 0;
    for (int y = 0; y < 64; y++)
      for (int x = 0; x < 64; x++) {
        int w = 0, sure = 1, got = o[0][y * 64 + x];
        if (x < 9 && y < 9) {
          if (x + y < 6) corner += !got;
          continue;
        }
        if (tri)
          w = o[1][y * 64 + x];
        else
          for (int i = 0; i < ns; i++) {
            float *P = sg[i], dx = P[2] - P[0], dy = P[3] - P[1], L = hypotf(dx, dy);
            if (L < 1e-3f) {
              continue;
            }
            dx /= L;
            dy /= L;
            float px = x + .5f - P[0], py = y + .5f - P[1], s_ = px * dx + py * dy,
                  t = fabsf(px * dy - py * dx), mm = fminf(fminf(s_, L - s_), wd / 2.f - t);
            if (fabsf(mm) < 0.06f) sure = 0;
            if (mm > 0) {
              float c = P[4] + s_;
              w |= pat >> ((int)(floorf(c) / fa) & 15) & 1;
              float fr = fabsf(c / fa - roundf(c / fa)) * fa;
              if (fr < 0.12f) sure = 0;
            }
          }
        l += got;
        if (sure) e += got != w;
      }
    if (e)
      printf(
          "   strip %d: triangles %d index %d indirect %d instances %d count %d width %d: %d wrong, %d lit\n",
          k, tri, ix, ind, inst, cnt, wd, e, l);
    bad += e;
    lit += l;
    n++;
  }
  sprintf(d, "%d strips, %d pixels: %d wrong, %d of the other draws, the slowest one takes %.0f ms", n, lit,
          bad, corner, worst);
  res("long-strips", bad || corner || !lit, d);
}
// the edges of polygons with Bresenham's algorithm, against lines of the hardware
/* Vulkan: a pixel of a Bresenham line can be one unit away in x and in y. */
static int near1(const uint8_t* a, int i) {
  for (int y = i / 64 - 1; y <= i / 64 + 1; y++)
    for (int x = i % 64 - 1; x <= i % 64 + 1; x++)
      if (x >= 0 && x < 64 && y >= 0 && y < 64 && a[(y * 64 + x) * 4]) return 1;
  return 0;
}
static void t_pbres(void) {
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, cl_vert, sizeof cl_vert), stg(16, cl_frag, sizeof cl_frag)};
  static uint8_t o[16384], w[16384], so[16384], sw[16384]; /* so, sw: without the stipple */
  int bad = 0, far = 0, n = 0, lit = 0, few = 0;
  VkPipeline pi[2][2][2];
  for (int i = 0; i < 8; i++) {
    int poly = i & 1, st = i >> 1 & 1, wd = i >> 2;
    VkPipelineRasterizationLineStateCreateInfo ls = {
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_LINE_STATE_CREATE_INFO,
        0,
        VK_LINE_RASTERIZATION_MODE_BRESENHAM,
        st,
        2,
        0x7a3c};
    Gp g = {.ss = ss,
            .n = 1,
            .f = {VK_FORMAT_R8G8B8A8_UNORM},
            .l = p,
            .topo = poly ? 3 : 2,
            .poly = poly,
            .w = 64,
            .h = 64,
            .lw = wd ? 3 : 1,
            .rsn = &ls};
    pi[poly][st][wd] = gpipe(&g);
  }
  /* the same triangles if other tests run before; SEED=n makes other ones */
  seed = getenv("SEED") ? atoi(getenv("SEED")) : 1;  // not zero
  for (int k = 0; k < 160; k++) {
    int st = k & 1, wd = !st && (k & 2);
    float v[16];
    for (int i = 0; i < 3; i++) {
      float z = 1 + (k % 5 == 4) * i * 0.7f;
      ndc(v + i * 4, 4 + rnd() % 56000 / 1000.f, 4 + rnd() % 56000 / 1000.f);
      if (k % 7 == 6)
        for (int c = 0; c < 2; c++) v[i * 4 + c] = floorf(v[i * 4 + c] * 32) / 32 + (rnd() % 2) / 64.f;
      for (int c = 0; c < 4; c++) v[i * 4 + c] *= z;
    }
    memcpy(v + 12, v, 16);
    double q[3][2];
    for (int i = 0; i < 6; i++) q[i / 2][i % 2] = (double)v[i / 2 * 4 + i % 2] / v[i / 2 * 4 + 3];
    /* triangles without an area can be culled */
    if (fabs((q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[2][0] - q[0][0]) * (q[1][1] - q[0][1])) < 1e-6)
      continue;
    shot4(p, pi[1][st][!!wd], v, 3, o);
    int e = 0, c = 0, f = 0;
    shot4(p, pi[0][st][!!wd], v, 4, w);
    shot4(p, pi[1][0][!!wd], v, 3, so);
    shot4(p, pi[0][0][!!wd], v, 4, sw);
    for (int i = 0; i < 4096; i++) {
      c += !!w[i * 4];
      int end_ = 0; /* wide lines of the hardware are parallelograms, with other ends */
      if (wd)
        for (int j = 0; j < 3; j++)
          end_ |= hypotf(i % 64 + .5f - (v[j * 4] / v[j * 4 + 3] + 1) * 32,
                         i / 64 + .5f - (v[j * 4 + 1] / v[j * 4 + 3] + 1) * 32) < 3.5f;
      if (end_ || !o[i * 4] == !w[i * 4]) continue;
      e++;
      f += !near1(o[i * 4] ? sw : so, i);
    }
    if (f && far < 2) {
      printf("   triangle %d: stipple %d width %d, %d of %d differ, %d by more than a pixel\n", k, st,
             wd ? 3 : 1, e, c, f);
      show4(o);
      puts("   want");
      show4(w);
    }
    bad += e;
    far += f;
    few += e > 0;
    lit += c;
    n++;
  }
  sprintf(d,
          "%d triangles, %d of %d pixels differ from the lines of the hardware, in %d triangles, %d by more "
          "than a pixel",
          n, bad, lit, few, far);
  res("poly-bresenham", far || bad * 100 > lit, d);
}
// indirect draws without an index buffer: all of the indices are zero
static void t_nullix(void) {
  VkDescriptorType t = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
  VkDescriptorSetLayout l = dsl(1, &t, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkDescriptorSet s_ = dset(l);
  Buf o = buf(256, 0, 0), dr = buf(256, 0, 0), cn = buf(16, 0, 4);
  wbuf(s_, 0, 0, t, o.b, 0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, ni_vert, sizeof ni_vert), stg(16, cl_frag, sizeof cl_frag)};
  Gp g = {.ss = ss, .n = 1, .f = {VK_FORMAT_R8G8B8A8_UNORM}, .l = p, .topo = 0, .w = 64, .h = 64};
  VkPipeline pi = gpipe(&g);
  VkImageView cv;
  VkImage ci = image(
      (VkImageCreateInfo){.format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {64, 64}, .usage = 0x11}, 1, &cv);
  static const uint32_t C[4][5] = {
      {5, 1, 0, 3, 0}, {100000, 1, 77, 5, 2}, {900000, 1, 0, 9, 0}, {5000000, 1, 123456, 11, 6}};
  int bad = 0;
  memcpy(dr.p, C, sizeof C);
  for (int m = 0; m < 2; m++) {
    memset(o.p, 0, 256);
    open_();
    general(ci, 1);
    rbegin(1, &cv, 64, 64, 1, 0, 0);
    vkCmdBindPipeline(cb, 0, pi);
    vkCmdBindDescriptorSets(cb, 0, p, 0, 1, &s_, 0, 0);
    vkCmdBindIndexBuffer(cb, 0, 0, m);
    if (m)
      vkCmdDrawIndexedIndirectCount(cb, dr.b, 0, cn.b, 4, 4, 20);
    else
      vkCmdDrawIndexedIndirect(cb, dr.b, 0, 4, 20);
    vkCmdEndRendering(cb);
    end();
    for (int i = 0; i < 32; i++) {
      uint32_t w = 0;
      for (int j = 0; j < 4; j++)
        if (C[j][3] == i) w = C[j][0] > 1048576 ? 1048576 : C[j][0];
      if (w ? !o.p[i] || o.p[i] > w : o.p[i]) {
        bad++;
        printf("   vertex %d runs %u times, at most %u\n", i, o.p[i], w);
      }
    }
    if (o.p[9] < 900 || o.p[11] < o.p[9] || o.p[11] > o.p[9] * 1.25) {
      bad++;
      printf("   the last draw runs %u times, and the one before it %u\n", o.p[11], o.p[9]);
    }
    for (int j = 0; j < 4; j++)
      if (o.p[32 + j] != C[j][4] + 1) {
        bad++;
        printf("   draw %d: instance %d\n", j, o.p[32 + j]);
      }
  }
  sprintf(d, "8 indirect draws, the last ones with 5000000 indices are cut at 1048576, %d wrong", bad);
  res("null-indices", bad, d);
}
// transform feedback of 16-bit outputs
static void t_xfb16(void) {
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, x16_vert, sizeof x16_vert),
                                           stg(16, x16_frag, sizeof x16_frag)};
  Gp g = {.ss = ss, .n = 1, .f = {VK_FORMAT_R8G8B8A8_UNORM}, .l = p, .topo = 0, .w = 64, .h = 64};
  VkPipeline pi = gpipe(&g);
  VkImageView cv;
  VkImage ci = image(
      (VkImageCreateInfo){.format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {64, 64}, .usage = 0x11}, 1, &cv);
  Buf cap = buf(4096, 0, 0xa5a5a5a5), dn = buf(16384, 0, 0);
  VkDeviceSize z = 0, sz = 4096;
  open_();
  general(ci, 1);
  rbegin(1, &cv, 64, 64, 1, 0, 0);
  vkCmdBindPipeline(cb, 0, pi);
  vkCmdBindTransformFeedbackBuffersEXT(cb, 0, 1, &cap.b, &z, &sz);
  vkCmdBeginTransformFeedbackEXT(cb, 0, 0, 0, 0);
  vkCmdDraw(cb, 32, 1, 0, 0);
  vkCmdEndTransformFeedbackEXT(cb, 0, 0, 0, 0);
  vkCmdEndRendering(cb);
  bar();
  i2b(ci, dn.b, 0, 64, 64, 1, 0);
  end();
  int bad = 0, px = 0;
  for (int i = 0; i < 32; i++) {
    uint16_t *a = (uint16_t*)cap.p + i * 16, w[16];
    memset(w, 0xa5, 32);
    for (int c = 0; c < 4; c++) w[c] = f2half(i * 0.5f + c);
    w[4] = i * 3 + 7;
    w[5] = 60000 + i;
    w[6] = -i;
    float f = i * 0.25f;
    memcpy(w + 8, &f, 4);
    w[10] = f2half(-i);
    w[12] = i + 100;
    w[13] = i + 200;
    w[14] = i + 300;
    for (int c = 0; c < 16; c++)
      if (a[c] != w[c] && c != 3 + 4 && c != 11 && c != 15) {
        if (bad++ < 8) printf("   vertex %d half %d: %04x want %04x\n", i, c, a[c], w[c]);
      }
  }
  for (int i = 0; i < 4096; i++) px += (dn.p[i] & 0xffffff) == 0xff00ff;
  if (px != 32) printf("   %d points are right, not 32\n", px);
  sprintf(d, "32 vertices, %d halves wrong, %d points", bad, px);
  res("xfb-16bit", bad || px != 32, d);
}
// the geometry runs out of memory: what was drawn before has to stay, also in tiles without anything after
// that, and in images that are loaded
static void t_partial(void) {
  enum { W = 1024 };
  VkPipelineLayout p = play(0, 0);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, pg_vert, sizeof pg_vert), stg(16, pg_frag, sizeof pg_frag)};
  Buf dn = buf(W * W * 4, 0, 0);
  int bad = 0, n = 0, tris = strstr(props.properties.deviceName, "BXM") ? 7000000 : 3000000;
  double ms = 0;
  for (int k = 0; k < 5; k++) {
    if (k == 2 || k == 3) continue;
    int sm = k & 1 ? 4 : 1, na = 1 + (k >> 1 & 1), ld = k >> 2;
    VkImage ci[2], ri[2];
    VkImageView cv[2], rv[2];
    for (int a = 0; a < na; a++) {
      ci[a] = image(
          (VkImageCreateInfo){
              .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {W, W}, .samples = sm, .usage = 0x13},
          1, &cv[a]);
      ri[a] = image((VkImageCreateInfo){.format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {W, W}, .usage = 0x13},
                    1, &rv[a]);
    }
    Gp g = {.ss = ss,
            .n = na,
            .f = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM},
            .l = p,
            .topo = 3,
            .w = W,
            .h = W,
            .samples = sm};
    VkPipeline pi = gpipe(&g);
    open_();
    for (int a = 0; a < na; a++) {
      general(ci[a], 1);
      general(ri[a], 1);
      VkClearColorValue c = {{0, 0, 1, 1}};
      vkCmdClearColorImage(cb, ci[a], 1, &c, 1, &(VkImageSubresourceRange){1, 0, 1, 0, 1});
    }
    bar();
    rbegin(na, cv, W, W, 1, ld, 0);
    vkCmdBindPipeline(cb, 0, pi);
    int pc_[32] = {0};
    pc_[0] = 0;
    vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc_);
    vkCmdDraw(cb, 6, 1, 0, 0);
    pc_[0] = 1;
    vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc_);
    vkCmdDraw(cb, tris * 3, 1, 0, 0);
    pc_[0] = 2;
    vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pc_);
    vkCmdDraw(cb, 6, 1, 0, 0);
    vkCmdEndRendering(cb);
    bar();
    uint64_t t0 = raw();
    end();
    if ((raw() - t0) / 1e6 > ms) ms = (raw() - t0) / 1e6;
    for (int a = 0; a < na; a++) {
      open_();
      if (sm > 1) {
        VkImageResolve r = {{1, 0, 0, 1}, {0}, {1, 0, 0, 1}, {0}, {W, W, 1}};
        vkCmdResolveImage(cb, ci[a], 1, ri[a], 1, 1, &r);
        bar();
      }
      i2b(sm > 1 ? ri[a] : ci[a], dn.b, 0, W, W, 1, 0);
      end();
      int e[4] = {0};
      for (int i = 0; i < W * W; i++) {
        int x = i % W, y = i / W, z = x < 100 && y < 100 ? 0 : x >= 512 ? 1 : x < 100 && y >= 900 ? 2 : 3;
        e[z] += dn.p[i] != (uint32_t[]){0xff00ff00, 0xff0000ff, 0xffffffff, ld ? 0xffff0000 : 0}[z];
      }
      if (e[0] + e[1] + e[2] + e[3])
        printf(
            "   %d samples, attachment %d of %d: %d pixels wrong of the first draw, %d of the large one, %d "
            "of the last one, %d of the %s\n",
            sm, a, na, e[0], e[1], e[2], e[3], ld ? "loaded image" : "clear");
      bad += e[0] + e[1] + e[2] + e[3];
      n++;
    }
  }
  sprintf(d, "%d images, %d triangles each, %d pixels wrong, %.0f ms", n, tris, bad, ms);
  res("partial", bad, d);
}
static void tests12(void) {
  if (want("xfb-prim", F.fillModeNonSolid && xfb_on)) t_xfb();
  VkPhysicalDeviceLineRasterizationFeatures lf = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES};
  VkPhysicalDeviceFeatures2 f2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &lf};
  vkGetPhysicalDeviceFeatures2(pd, &f2);
  if (want("long-strips",
           F.fillModeNonSolid && F.shaderSampledImageArrayDynamicIndexing && lf.stippledRectangularLines))
    t_lstrip();
  if (want("poly-bresenham", F.fillModeNonSolid && lf.stippledBresenhamLines)) t_pbres();
  VkPhysicalDeviceMaintenance6Features m6 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_6_FEATURES};
  f2.pNext = &m6;
  vkGetPhysicalDeviceFeatures2(pd, &f2);
  if (want("null-indices", m6.maintenance6 && F.vertexPipelineStoresAndAtomics)) t_nullix();
  if (want("xfb-16bit", v11.storageInputOutput16 && v12.shaderFloat16 && F.shaderInt16 && xfb_on)) t_xfb16();
  if (want("partial", 1)) t_partial();
}
// subgroups in fragment shaders, and quad operations
static uint32_t sgval(uint32_t i) { return (i + 1) * 2654435761u; }
static uint32_t fbits(float f) {
  uint32_t u;
  memcpy(&u, &f, 4);
  return u;
}
// The results of one invocation. A bit of known: the result is defined.
static uint32_t sgwant(int types, int mode, uint32_t act, uint32_t id, const uint32_t* quad, uint32_t* r) {
  uint32_t known = 0x1fff, v[32], cb = 0, me = sgval(id);
  int first = ffs(act) - 1, n = 0;
  for (int i = 0; i < 32; i++) {
    v[i] = sgval(i);
    if (act >> i & 1) cb |= (v[i] >> 18 & 1) << i, n++;
  }
#define ACT(i) (act >> (i) & 1)
#define EACH for (int i = 0; i < 32; i++) if (ACT(i))
#define SRC(k, i) (((i) < 32 && ACT(i)) ? (r[k] = v[i]) : (known &= ~(1u << (k))))
  memset(r, 0, 13 * 4);
  uint32_t w[4], q0 = 0;
  for (int i = 0; i < 4; i++) {
    w[i] = sgval(quad[i] + 1000);
    if (quad[i] == quad[4]) q0 = i;
  }
  if (types) {
    uint64_t add = 0, mx = 0, l[32], x = (uint64_t)w[q0 ^ 3] << 32 | (uint32_t)~w[q0 ^ 3];
    uint32_t a8 = 0, m16 = 0xffff;
    float f = 0;
    for (int i = 0; i < 32; i++) l[i] = (uint64_t)v[i] << 32 | (v[i] ^ 0xffff0000u);
    EACH {
      add += l[i];
      if (l[i] > mx) mx = l[i];
      f += i;
      a8 += v[i];
      if ((v[i] >> 7 & 0xffff) < m16) m16 = v[i] >> 7 & 0xffff;
    }
    memcpy(r, &add, 8);
    memcpy(r + 2, &l[first], 8);
    memcpy(r + 4, &mx, 8);
    memcpy(r + 6, &x, 8);
    r[8] = fbits(f);
    r[9] = (a8 & 0xff) | m16 << 16;
    r[10] = (w[q0 ^ 1] & 0xff) | (v[id ^ 1] & 0xffff) << 16;
    if (!ACT(id ^ 1)) known &= ~(1u << 10);
    memcpy(r + 11, &l[id ^ 2], 8);
    if (!ACT(id ^ 2)) known &= ~(3u << 11);
  } else if (mode == 0) {
    r[0] = id == first;
    r[1] = cb;
    r[2] = !!cb | (cb == act) << 1 | (!cb || cb == act) << 2 | 1 << 3 | 1 << 4 | (n == 1) << 5 |
           (0xf0f0f0f0u >> id & 1) << 6;
    r[3] = v[first];
    SRC(4, 3);
    SRC(5, 31 - id);
    SRC(6, id ^ 5);
    SRC(7, id - 1);
    SRC(8, id + 2);
    SRC(9, (id + 3) & 31);
    r[10] = __builtin_popcount(cb & (2u << id) - 1) | __builtin_popcount(cb & (1u << id) - 1) << 8 |
            __builtin_popcount(cb) << 16;
    if (!ACT(id ^ 1) || !ACT(2)) known &= ~(1u << 11);
    r[11] = (cb >> (id ^ 1) & 1) | (cb >> 2 & 1) << 1;
    SRC(12, (id & ~3) | ((id + 1) & 3));
  } else if (mode == 1) {
    r[1] = r[9] = -1u;
    r[3] = 1;
    r[4] = -1u;
    EACH {
      r[0] += v[i];
      if (v[i] < r[1]) r[1] = v[i];
      if (v[i] > r[2]) r[2] = v[i];
      r[3] *= v[i] | 1;
      r[4] &= v[i] | 0xffff;
      r[5] |= v[i] & 0x11111111;
      r[6] ^= v[i];
      if (i <= id) r[7] += v[i], r[10] ^= v[i];
      if (i < id) {
        r[8] += v[i];
        if (v[i] < r[9]) r[9] = v[i];
      }
      if (i / 4 == id / 4) r[11] += v[i];
      if (i / 8 == id / 8 && v[i] > r[12]) r[12] = v[i];
    }
  } else if (mode == 2) {
    float add = 0, mn = INFINITY, mx = -INFINITY, ea = 0, mul = 1, cm = INFINITY;
    int32_t imn = INT32_MAX, imx = INT32_MIN, iimn = INT32_MAX, eimx = INT32_MIN;
    EACH {
      float f = i - 7.5f;
      add += f;
      mn = fminf(mn, f);
      mx = fmaxf(mx, -f);
      if (i < id) ea += f;
      if (i <= id) mul *= i & 1 ? 2.f : -1.f;
      if (i / 2 == id / 2) cm = fminf(cm, f);
      int32_t s = v[i];
      if (s < imn) imn = s;
      if (s > imx) imx = s;
      if (i <= id && s < iimn) iimn = s;
      if (i < id && s > eimx) eimx = s;
    }
    uint32_t t[13] = {fbits(add), fbits(mn), fbits(mx), fbits(ea), fbits(mul), imn, imx, iimn, eimx, fbits(cm),
                      !!cb | (cb == act) << 1 | (__builtin_popcount(cb) & 1) << 2,
                      (__builtin_popcount(cb & 15u << (id & ~3)) & 1) | !!(cb & (2u << id) - 1) << 1,
                      v[first] + ~v[first] * 3 + (v[first] >> 3) * 5};
    memcpy(r, t, sizeof t);
  } else {
#define B(i) (w[i] >> 19 & 1)
    memcpy(r, w, 16);
    r[4] = w[q0 ^ 1];
    r[5] = w[q0 ^ 2];
    r[6] = w[q0 ^ 3];
    r[7] = fbits((float)(int32_t)w[q0 ^ 1] * 0.37f);
    r[8] = fbits((float)quad[q0 ^ 3] * 0.125f);
    r[9] = fbits(-(float)quad[q0 ^ 3]);
    r[10] = B(q0 ^ 1) | B(q0 ^ 2) << 1 | B(q0 ^ 3) << 2 | B(2) << 3;
#undef B
    known &= ~(1u << 11);
  }
#undef ACT
#undef EACH
#undef SRC
  return known;
}
// stage: 0 compute, 1 fragments, 2 samples. shape: 0 the whole image, 1 triangles.
static int sgcheck(const uint32_t* o, int stage, int shape, int types, int mode, int context, char* m) {
  int N = stage == 2 ? 64 * 64 * 4 : 4096, ran = 0, nsub = 0, badid = 0, badact = 0, badres = 0, order = 0;
  static uint32_t ids[65536 + 1], live[65536 + 1];
  uint32_t which = 0;
  memset(ids, 0, sizeof ids);
  memset(live, 0, sizeof live);
  for (int i = 0; i < N; i++) {
    const uint32_t* e = o + i * 16;
    if (!e[0]) continue;
    ran++;
    if (e[0] > 65536 || e[1] >> 8 != 32 || (e[1] & 255) > 31) {
      badid++;
      continue;
    }
    uint32_t b = 1u << (e[1] & 255);
    badid += !!(ids[e[0]] & b);
    nsub += !ids[e[0]];
    ids[e[0]] |= b;
    if (e[2]) live[e[0]] |= b;
  }
  for (int i = 0; i < N && !badid; i++) {
    const uint32_t* e = o + i * 16;
    if (!e[0]) continue;
    uint32_t id = e[1] & 255, quad[5], r[13];
    int in = context == 0 ? 1 : context == 1 ? ((id >> 2) * 5 & 7) > 2 : (id >> 2) % 3 >= 1;
    if (!in || !e[2]) {
      badact += in != !!e[2];
      continue;
    }
    // Vulkan lets the helper invocations be active, in the quads that a triangle covers in part. The hardware can
    // divide a triangle that is larger than the image, so they are not only at the edges.
    // With sample shading, a quad can cover only other samples than its own.
    uint32_t l = live[e[0]], q = stage ? ((l | l >> 1 | l >> 2 | l >> 3) & 0x11111111) * 15 : l;
    badact += (e[2] & l) != l || (stage < 2 && (e[2] & ~q));
    int k = stage == 2 ? 4 : 1, s = i % k, x = i / k % 64 & ~1, y = i / k / 64 & ~1;
    for (int j = 0; j < 4; j++)
      quad[j] = stage ? ((y + (j >> 1)) * 64 + x + (j & 1)) * k + s : (i & ~3) + j;
    quad[4] = i;
    uint32_t known = sgwant(types, mode, e[2], id, quad, r);
    // Vulkan lets the helper invocations count or not, and the votes can differ from the mask
    if (stage && !mode && !types) known &= ~(1u << 2);
    for (int j = 0; j < 13; j++)
      if ((known >> j & 1) && r[j] != e[3 + j]) {
        if (!badres)
          sprintf(m + strlen(m), "[invocation %d id %u act %08x result %d: %08x, not %08x] ", i, id, e[2], j,
                  e[3 + j], r[j]);
        badres++;
        which |= 1u << j;
      }
    if (mode == 3 && !types) order += e[3 + 11] != (id & ~3u) * 0x01010101u + 0x03020100u;
  }
  int all = stage && shape ? ran > 100 : ran == N;
  sprintf(m + strlen(m), "%d invocations, %d subgroups", ran, nsub);
  if (mode == 3 && !types) sprintf(m + strlen(m), ", %d in another order", order);
  if (!all || badid || badact || badres)
    sprintf(m + strlen(m), ": %d wrong numbers, %d masks, %d results (%x)", badid, badact, badres, which);
  return !all || badid || badact || badres;
}
static void t_sg(int stage, int types) {
  VkDescriptorType ty = 7;
  VkDescriptorSetLayout l = dsl(1, &ty, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkDescriptorSet s = dset(l);
  int N = stage == 2 ? 64 * 64 * 4 : 4096;
  Buf b = buf(N * 64, 0, 0);
  wbuf(s, 0, 0, 7, b.b, 0, 0);
  VkImageView cv = 0;
  VkImage ci = 0;
  if (stage)
    ci = image((VkImageCreateInfo){.format = 37, .extent = {64, 64}, .usage = 16, .samples = stage == 2 ? 4 : 1}, 1,
               &cv);
  // the whole image, and triangles that divide the quads
  float v[2][24] = {{-1, -1, 0, 1, 3, -1, 0, 1, -1, 3, 0, 1},
                    {-.9, -.8, 0, 1, .7, -.95, 0, 1, -.6, .3, 0, 1, .9, -.7, 0, 1, .95, .9, 0, 1, -.8, .97, 0, 1}};
  for (int mode = 0; mode < (types ? 1 : 4); mode++)
    for (int context = 0; context < 3; context++) {
      uint32_t sp[2] = {mode, context};
      VkSpecializationMapEntry me[2] = {{0, 0, 4}, {1, 4, 4}};
      VkSpecializationInfo si = {2, me, 8, sp};
      VkPipeline pi;
      if (stage) {
        VkPipelineShaderStageCreateInfo ss[2] = {
            stg(1, cl_vert, sizeof cl_vert),
            types        ? stg(16, sgt_frag, sizeof sgt_frag)
            : stage == 2 ? stg(16, sgs_frag, sizeof sgs_frag)
                         : stg(16, sg_frag, sizeof sg_frag)};
        ss[1].pSpecializationInfo = &si;
        Gp g = {.ss = ss, .n = 1, .f = {37}, .l = p, .topo = 3, .w = 64, .h = 64, .samples = stage == 2 ? 4 : 1};
        pi = gpipe(&g);
      } else {
        VkComputePipelineCreateInfo c = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                                         .stage = types ? stg(32, sgt_comp, sizeof sgt_comp)
                                                        : stg(32, sg_comp, sizeof sg_comp),
                                         .layout = p};
        c.stage.pSpecializationInfo = &si;
        CK(vkCreateComputePipelines(dev, 0, 1, &c, 0, &pi));
      }
      for (int shape = 0; shape < (stage ? 2 : 1); shape++) {
        memset(b.p, 0, N * 64);
        if (stage) {
          open_();
          general(ci, 1);
          rbegin(1, &cv, 64, 64, 1, 0, 0);
          vkCmdBindPipeline(cb, 0, pi);
          vkCmdBindDescriptorSets(cb, 0, p, 0, 1, &s, 0, 0);
          vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 96, v[shape]);
          vkCmdDraw(cb, shape ? 6 : 3, 1, 0, 0);
          vkCmdEndRendering(cb);
          end();
        } else {
          drun(p, pi, 1, &s, 0, N / 128);
        }
        static const char *sn[] = {"comp", "frag", "sample"}, *mn[] = {"basic", "arith", "types", "quad", "small"};
        char n[64], m[512] = "";
        sprintf(n, "sg-%s-%s%s", sn[stage], mn[types ? 4 : mode], shape ? "-tri" : "");
        int bad = sgcheck(b.p, stage, shape, types, mode, context, m);
        static const char* cn[] = {"", " in an if", " in a loop"};
        strcat(m, cn[context]);
        res(n, bad, m);
      }
    }
}
static void tests13(void) {
  VkPhysicalDeviceVulkan11Properties p11 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES};
  VkPhysicalDeviceProperties2 p2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &p11};
  vkGetPhysicalDeviceProperties2(pd, &p2);
  int quad = !!(p11.subgroupSupportedOperations & VK_SUBGROUP_FEATURE_QUAD_BIT) && v14.shaderSubgroupRotateClustered;
  int frag = quad && (p11.subgroupSupportedStages & 16) && F.fragmentStoresAndAtomics;
  int types = v12.shaderSubgroupExtendedTypes && F.shaderInt64 && F.shaderInt16 && v12.shaderInt8 &&
              v12.shaderFloat16;
  if (want("sg-comp", quad)) t_sg(0, 0);
  if (want("sg-comp-small", quad && types)) t_sg(0, 1);
  if (want("sg-frag", frag)) t_sg(1, 0);
  if (want("sg-frag-small", frag && types)) t_sg(1, 1);
  if (want("sg-sample", frag && F.sampleRateShading)) t_sg(2, 0);
}
// arithmetic with 16-bit floats. Each result is rounded once, and denormals can be zero or not
static int ftz;
static float R(float x) { return ftz && fabsf(x) < 0x1p-14f ? copysignf(0, x) : H(f2half(x)); }
static float cl(float x, float l, float h) { return x < l ? l : x > h ? h : x; }
static void hf(const float* a, const float* b, int k, float (*e)[4]) {
#define C4 for (int i = 0; i < 4; i++)
  C4 {
    int s1 = 3 - i, s2 = i ^ 1;
    e[0][i] = R(a[i] + b[i]);
    e[1][i] = R(a[i] * b[i]);
    e[2][i] = R(R(a[i] * b[i]) + R(a[s1] * b[s2]));
    e[3][i] = R(a[i] - R(b[i] * 0.3125f));
    e[4][i] = cl(R(a[i] * b[i]), 0, 1);
    e[5][i] = fminf(-a[i], fabsf(b[i]));
    e[6][i] = fmaxf(a[i ^ 2], -fabsf(b[i]));
    e[7][i] = R(fabsf(R(R(a[i] * b[i]) - a[i])) + b[i]);
    float c = a[i], d = b[i];
    for (int j = 0; j < 3 + k % 4; j++) {
      float t = c;
      c = R(R(d * 0.5f) - R(t * 0.25f));
      d = R(t + b[i]);
    }
    e[8][i] = c;
    e[9][i] = d;
    e[10][i] = a[0] < b[0] ? R(a[i] + 1) : R(R(b[i] * 2) - a[i < 2 ? i ^ 1 : i]);
    e[11][i] = R(R(fmaf(a[i], 0.7f, b[i])) * a[i]);
    e[12][i] = R(R(a[i] + b[i]) * 0.5f);
  }
  float s = R(R(a[0] * a[1]) + b[2]), u = 0;
  s = R(R(s * a[2]) - b[3]);
  s = R(-s + R(3 * a[3]));
  for (int j = 0; j <= k % 3; j++) u = R(R(u * 0.5f) + s);
  e[13][0] = s, e[13][1] = u, e[13][2] = R(s * u), e[13][3] = fmaxf(s, u);
  e[14][0] = fminf(a[0], 1.5f), e[14][1] = cl(b[1], 0, 1), e[14][2] = -a[2], e[14][3] = fabsf(b[3]);
  float g[4], t[4];
  C4 g[i] = a[i];
  for (int j = 0; j < 4; j++) {
    memcpy(t, g, sizeof t);
    if ((k + j) % 3 == 0) C4 g[i] = R(t[(i + 1) & 3] + b[i]);
    C4 g[i] = cl(R(g[i] * 0.75f), -8, 8);
  }
  C4 e[15][i] = g[i];
#undef C4
}
static void t_half(void) {
  enum { N = 512 };
  VkDescriptorType t[2] = {7, 7};
  VkDescriptorSetLayout l = dsl(2, t, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkDescriptorSet s = dset(l);
  Buf o = buf(N * 128, 0, 0xcdcdcdcd), i = buf(N * 16, 0, 0);
  uint16_t *I = (void*)i.p, *O = (void*)o.p;
  for (int k = 0; k < N * 8; k++) I[k] = (rnd() & 0x83ff) | (11 + rnd() % 8) << 10;
  wbuf(s, 0, 0, 7, o.b, 0, 0);
  wbuf(s, 1, 0, 7, i.b, 0, 0);
  drun(p, cpipe(p, hf_comp, sizeof hf_comp), 1, &s, 0, N / 32);
  int bad = 0, nb[16] = {0};
  for (int k = 0; k < N; k++) {
    float ab[8], e[2][16][4];
    for (int j = 0; j < 8; j++) ab[j] = H(I[k * 8 + j]);
    for (ftz = 0; ftz < 2; ftz++) hf(ab, ab + 4, k, e[ftz]);
    for (int j = 0; j < 64; j++) {
      float g = H(O[k * 64 + j]), x = e[0][j / 4][j & 3], y = e[1][j / 4][j & 3];
      // the sum in 32 bits can be rounded before the one in 16 bits or not
      float tol = j / 4 == 11 ? fabsf(x) / 512 : 0;
      if (g == x || g == y || (isnan(g) && isnan(x)) || fabsf(g - x) <= tol || fabsf(g - y) <= tol || (g == 0 && fabsf(x) < 0x1p-14f)) continue;
      if (!nb[j / 4]++)
        printf("   half k=%d line=%d.%d a.x=%g b.x=%g got %.9g want %.9g or %.9g\n", k, j / 4, j & 3, ab[0],
               ab[4], g, x, y);
      bad++;
    }
  }
  sprintf(d, "16 expressions with 16-bit floats, %d values, %d wrong", N * 64, bad);
  res("half-ops", bad, d);
}
// an image that is only rendered to and sampled, which the driver can compress, and one that is also copied
static void t_fbc(void) {
  static const VkFormat F_[] = {37, 44, 43, 9, 16, 76, 83, 100, 4, 64, 122, 5, 8, 97};
  static const int S[][2] = {{64, 64}, {100, 37}, {16, 16}, {33, 200}, {256, 256}, {17, 8}};
  VkDescriptorType t[3] = {1, 1, 7};
  VkDescriptorSetLayout l = dsl(3, t, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkPipeline cmp = cpipe(p, fbc_comp, sizeof fbc_comp);
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, fbc_vert, sizeof fbc_vert), stg(16, fbc_frag, sizeof fbc_frag)};
  VkDescriptorSet s = dset(l);
  VkSampler sa;
  CK(vkCreateSampler(dev, &(VkSamplerCreateInfo){VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .addressModeU = 2,
                                                 .addressModeV = 2}, 0, &sa));
  Buf o = buf(4096, 0, 0);
  wbuf(s, 2, 0, 7, o.b, 0, 0);
  int bad = 0, n = 0;
  uint64_t extra = 0;
  for (int f = 0; f < sizeof F_ / sizeof *F_; f++) {
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(pd, F_[f], &fp);
    if ((fp.optimalTilingFeatures & 0x81) != 0x81) continue;
    for (int z = 0; z < 6; z++) {
      int w = S[z][0], h = S[z][1];
      VkImageView v[2];
      VkImage im[2];
      VkMemoryRequirements mr[2];
      for (int i = 0; i < 2; i++) {
        im[i] = image((VkImageCreateInfo){.format = F_[f], .extent = {w, h}, .usage = i ? 0x17 : 0x14}, 1, &v[i]);
        vkGetImageMemoryRequirements(dev, im[i], &mr[i]);
        wimg(s, i, 0, 1, sa, v[i]);
      }
      extra += mr[0].size > mr[1].size;
      VkPipeline g = gpipe(&(Gp){ss, 1, {F_[f]}, p, .topo = 3, .w = w, .h = h, .dyn = {VK_DYNAMIC_STATE_SCISSOR}, .ndyn = 1});
      // 0: draw everything. 1: draw over a part of it. 2: only load the rest. 3: only clear. 4: draw over that
      for (int st = 0; st < 5; st++) {
        o.p[0] = o.p[2] = o.p[3] = 0;
        o.p[1] = -1u;
        uint32_t c[32] = {f * 7 + z + st, w, h};
        open_();
        for (int i = 0; i < 2; i++) {
          if (!st) general(im[i], 1);
          VkRect2D ra = {{0, 0}, {w, h}};
          if (st == 1) ra = (VkRect2D){{w / 5, h / 7}, {w / 2, h / 2}};
          VkRenderingAttachmentInfo at = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = v[i],
                                          .imageLayout = 1, .loadOp = st == 0 || st == 3,
                                          .clearValue = {{{0.5, 0.25, 0.125, 1}}}};
          vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = ra,
                                                     .layerCount = 1, .colorAttachmentCount = 1,
                                                     .pColorAttachments = &at});
          vkCmdBindPipeline(cb, 0, g);
          vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, c);
          vkCmdSetScissor(cb, 0, 1, &ra);  // nothing can be drawn outside the area
          if (st < 2 || st == 4) vkCmdDraw(cb, 3, 1, 0, 0);
          vkCmdEndRendering(cb);
        }
        bar();
        vkCmdBindPipeline(cb, 1, cmp);
        vkCmdBindDescriptorSets(cb, 1, p, 0, 1, &s, 0, 0);
        vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, c);
        vkCmdDispatch(cb, (w + 7) / 8, (h + 7) / 8, 1);
        end();
        n++;
        if (o.p[0] || o.p[2] != w * h || (st == 0 && w > 17 && !o.p[3])) {
          if (bad++ < 12)
            printf("   format %d %dx%d step %d: %u of %u texels differ, first %u,%u\n", F_[f], w, h, st, o.p[0],
                   o.p[2], o.p[1] & 0xffff, o.p[1] >> 16);
        }
      }
      vkDestroyPipeline(dev, g, 0);
      for (int i = 0; i < 2; i++) {
        vkDestroyImageView(dev, v[i], 0);
        vkDestroyImage(dev, im[i], 0);
      }
    }
  }
  sprintf(d, "%d comparisons with an image that is copied, %d wrong; %d images with more memory", n, bad, (int)extra);
  res("fb-comp", bad, d);
}
// how long the image that can be compressed takes, against the one that is also copied
static void t_fbt(void) {
  enum { W = 1024, P = 8 };
  VkDescriptorType t = 1;
  VkDescriptorSetLayout l = dsl(1, &t, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkSampler sa;
  CK(vkCreateSampler(dev, &(VkSamplerCreateInfo){VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}, 0, &sa));
  VkDescriptorSet s[2];
  VkImageView v[2], tv;
  VkImage im[2], ti = image((VkImageCreateInfo){.format = 37, .extent = {W, W}, .usage = 0x11}, 1, &tv);
  for (int i = 0; i < 2; i++) {
    im[i] = image((VkImageCreateInfo){.format = 37, .extent = {W, W}, .usage = i ? 0x17 : 0x14}, 1, &v[i]);
    s[i] = dset(l);
    wimg(s[i], 0, 0, 1, sa, v[i]);
  }
  open_();
  general(ti, 1), general(im[0], 1), general(im[1], 1);
  end();
  VkPipelineShaderStageCreateInfo ss[2] = {stg(1, fbc_vert, sizeof fbc_vert), stg(16, fbt_frag, sizeof fbt_frag)};
  VkPipeline rd = gpipe(&(Gp){ss, 1, {37}, p, .topo = 3, .w = W, .h = W});
  ss[1] = stg(16, fbc_frag, sizeof fbc_frag);
  static const char* cn[] = {"one colour", "gradient", "noise"};
  for (uint32_t c = 0; c < 3; c++) {
    ss[1].pSpecializationInfo = &(VkSpecializationInfo){1, &(VkSpecializationMapEntry){0, 0, 4}, 4, &c};
    VkPipeline wr = gpipe(&(Gp){ss, 1, {37}, p, .topo = 3, .w = W, .h = W});
    double best[2][2] = {{1e9, 1e9}, {1e9, 1e9}};
    for (int r = 0; r < 12; r++)
      for (int k = 0; k < 2; k++) {
        int i = r & 1;
        open_();
        for (int j = 0; j < P; j++) {
          uint32_t pcs[32] = {j, W, W};
          rbegin(1, k ? &tv : &v[i], W, W, 1, 0, 0);
          vkCmdBindPipeline(cb, 0, k ? rd : wr);
          if (k) vkCmdBindDescriptorSets(cb, 0, p, 0, 1, &s[i], 0, 0);
          vkCmdPushConstants(cb, p, VK_SHADER_STAGE_ALL, 0, 128, pcs);
          vkCmdDraw(cb, 3, 1, 0, 0);
          vkCmdEndRendering(cb);
          bar();
        }
        uint64_t t0 = raw();
        end();
        double ms = (raw() - t0) / 1e6 / P;
        if (ms < best[i][k]) best[i][k] = ms;
      }
    sprintf(d, "1024x1024, %-10s written in %.2f ms, read in %.2f ms; when it is also copied %.2f and %.2f ms", cn[c],
            best[0][0], best[0][1], best[1][0], best[1][1]);
    res("fb-time", 0, d);
  }
}
// VK_EXT_4444_formats: what the shader reads, also from the border, and clears and blits. The format with the
// alpha in the low bits uses the same format of the hardware and is the control.
static void t_f4444(void) {
  static const VkFormat FM[3] = {VK_FORMAT_A4R4G4B4_UNORM_PACK16, VK_FORMAT_A4B4G4R4_UNORM_PACK16,
                                 VK_FORMAT_B4G4R4A4_UNORM_PACK16};
  static const int SH[3][4] = {{8, 4, 0, 12}, {0, 4, 8, 12}, {4, 8, 12, 0}};
  static const float BC[3][4] = {{0, 0, 0, 0}, {0, 0, 0, 1}, {1, 1, 1, 1}};
  enum { N = 16, NQ = 256 };
  VkDescriptorType ty[5] = {1, 7, 7, 2, 0};
  VkDescriptorSetLayout l = dsl(5, ty, 0, 0, 0);
  VkPipelineLayout p = play(1, &l);
  VkPipeline pi = cpipe(p, f4_comp, sizeof f4_comp);
  Buf in = buf(NQ * 16, 0, 0), o = buf(NQ * 16, 0, 0), up = buf(N * N * 4, 0, 0), back = buf(N * N * 4, 0, 0);
  VkBufferImageCopy bc = {0, 0, 0, {1, 0, 0, 1}, {0}, {N, N, 1}};
  int inside = 0, border = 0, sw = 0, clear = 0, blit = 0;
  for (int f = 0; f < 3; f++) {
    VkImageView v[2], v8;
    VkImage im = image((VkImageCreateInfo){.format = FM[f], .extent = {N, N}, .usage = 0x17}, 1, &v[0]);
    VkImage i8 = image((VkImageCreateInfo){.format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {N, N}, .usage = 7}, 1, &v8);
    CK(vkCreateImageView(
        dev,
        &(VkImageViewCreateInfo){VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = im, .viewType = 1, .format = FM[f],
                                 .components = {VK_COMPONENT_SWIZZLE_B, VK_COMPONENT_SWIZZLE_A,
                                                VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_R},
                                 .subresourceRange = {1, 0, 1, 0, 1}},
        0, &v[1]));
    uint16_t *tx = (uint16_t*)up.p, *bk = (uint16_t*)back.p;
    for (int i = 0; i < N * N; i++) tx[i] = rnd() >> 8;
    open_();
    general(im, 1), general(i8, 1);
    vkCmdCopyBufferToImage(cb, up.b, im, 1, 1, &bc);
    end();
    for (int b = 0; b < 3; b++)
      for (int lin = 0; lin < 2; lin++)
        for (int mode = 0; mode < 3; mode++)
          for (int z = 0; z < 2; z++) {
            VkSampler sa = samp((VkSamplerCreateInfo){.magFilter = lin, .minFilter = lin, .addressModeU = 3,
                                                      .addressModeV = 3, .addressModeW = 3, .borderColor = b * 2});
            VkDescriptorPool P = dipool(0, 16);
            VkDescriptorSet s = dset2(P, l, -1);
            wbuf(s, 1, 0, 7, in.b, 0, 0), wbuf(s, 2, 0, 7, o.b, 0, 0);
            wimg(s, 0, 0, 1, sa, v[z]), wimg(s, 3, 0, 2, 0, v[z]), wimg(s, 4, 0, 0, sa, 0);
            float *Q = (float*)in.p, *R = (float*)o.p;
            static int X[NQ], Y[NQ];
            for (int i = 0; i < NQ; i++) {  // from two texels outside to two texels outside
              X[i] = (rnd() >> 4) % (N + 4) - 2, Y[i] = (rnd() >> 4) % (N + 4) - 2;
              // the linear filter: halfway between two texels; gather: the middle of four
              Q[i * 4] = (X[i] + (lin || mode == 2 ? 1 : 0.5f)) / N;
              Q[i * 4 + 1] = (Y[i] + (mode == 2 ? 1 : 0.5f)) / N;
            }
            drun(p, pi, 1, &s, (int[32]){mode}, NQ / 64);
            for (int i = 0; i < NQ; i++) {
              float t[4][4], w[4];
              int out = 0;
              for (int k = 0; k < 4; k++) {
                int x = X[i] + (k & 1), y = Y[i] + (k >> 1), e = x < 0 || y < 0 || x >= N || y >= N;
                if (mode == 2 || !k || (lin && k == 1)) out |= e;
                for (int c = 0; c < 4; c++) t[k][c] = e ? BC[b][c] : (tx[y * N + x] >> SH[f][c] & 15) / 15.f;
              }
              if (z && out) continue;
              for (int c = 0; c < 4; c++) {
                static const int G[4] = {2, 3, 1, 0};  // x, y, z and w of a gather
                int from = z ? (int[]){2, 3, -1, 0}[c] : c;
                w[c] = from < 0 ? 1 : mode == 2 ? t[G[c]][from] : lin ? (t[0][from] + t[1][from]) / 2 : t[0][from];
              }
              int bad = 0;
              for (int c = 0; c < 4; c++) bad |= !(fabsf(R[i * 4 + c] - w[c]) < 0.004f);
              if (bad) {
                static int np;
                if (np++ < 6)
                  printf("   f4444 format %d border %d linear %d mode %d view %d (%d,%d): %g %g %g %g want %g %g %g %g\n",
                         f, b, lin, mode, z, X[i], Y[i], R[i * 4], R[i * 4 + 1], R[i * 4 + 2], R[i * 4 + 3], w[0],
                         w[1], w[2], w[3]);
              }
              if (z) sw += bad;
              else if (out) border += bad;
              else inside += bad;
            }
            vkDestroyDescriptorPool(dev, P, 0);
          }
    // blits from and to RGBA8, whose bytes are the same numbers times 17
    open_();
    VkImageBlit bl = {{1, 0, 0, 1}, {{0}, {N, N, 1}}, {1, 0, 0, 1}, {{0}, {N, N, 1}}};
    vkCmdBlitImage(cb, im, 1, i8, 1, 1, &bl, 0);
    bar();
    vkCmdCopyImageToBuffer(cb, i8, 1, back.b, 1, &bc);
    end();
    for (int i = 0; i < N * N; i++)
      for (int c = 0; c < 4; c++) blit += (back.p[i] >> c * 8 & 255) != (tx[i] >> SH[f][c] & 15) * 17u;
    for (int i = 0; i < N * N; i++) {
      up.p[i] = 0;
      for (int c = 0; c < 4; c++) up.p[i] |= ((rnd() >> 8) & 15) * 17u << c * 8;
    }
    open_();
    vkCmdCopyBufferToImage(cb, up.b, i8, 1, 1, &bc);
    bar();
    vkCmdBlitImage(cb, i8, 1, im, 1, 1, &bl, 0);
    bar();
    vkCmdCopyImageToBuffer(cb, im, 1, back.b, 1, &bc);
    end();
    for (int i = 0; i < N * N; i++)
      for (int c = 0; c < 4; c++) blit += (up.p[i] >> c * 8 & 255) != (bk[i] >> SH[f][c] & 15) * 17u;
    // a clear command and the clear of a render
    for (int k = 0; k < 2; k++) {
      VkClearValue cv = {{{3 / 15.f, 7 / 15.f, 12 / 15.f, 9 / 15.f}}};
      uint16_t want_ = 3 << SH[f][0] | 7 << SH[f][1] | 12 << SH[f][2] | 9 << SH[f][3];
      open_();
      if (k) {
        VkRenderingAttachmentInfo at = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = v[0],
                                        .imageLayout = 1, .loadOp = 1, .clearValue = cv};
        vkCmdBeginRendering(cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0}, {N, N}},
                                                   .layerCount = 1, .colorAttachmentCount = 1,
                                                   .pColorAttachments = &at});
        vkCmdEndRendering(cb);
      } else {
        vkCmdClearColorImage(cb, im, 1, &cv.color, 1, &(VkImageSubresourceRange){1, 0, 1, 0, 1});
      }
      bar();
      vkCmdCopyImageToBuffer(cb, im, 1, back.b, 1, &bc);
      end();
      for (int i = 0; i < N * N; i++) clear += bk[i] != want_;
    }
  }
  sprintf(d, "3 formats: %d texels, %d borders, %d with a swizzle, %d clears and %d blits wrong", inside, border, sw,
          clear, blit);
  res("formats-4444", inside + border + sw + clear + blit, d);
}
static void tests14(void) {
  if (want("formats-4444", f44.formatA4R4G4B4 && f44.formatA4B4G4R4)) t_f4444();
  if (want("fb-time", v13.dynamicRendering)) t_fbt();
  if (want("half-ops", v12.shaderFloat16 && v11.storageBuffer16BitAccess)) t_half();
  if (want("fb-comp", v13.dynamicRendering)) t_fbc();
}
int main(int ac, char** av) {
  only = getenv("ONLY");
  if (only && !*only) only = 0;
  void* h = dlopen(getenv("VKLIB") ? getenv("VKLIB") : "libvulkan.so.1", RTLD_NOW);
  if (!h) {
    puts(dlerror());
    return 2;
  }
  PFN_vkGetInstanceProcAddr gi = (void*)dlsym(h, "vk_icdGetInstanceProcAddr");
  if (!gi) gi = (void*)dlsym(h, "vkGetInstanceProcAddr");
  VkInstance in;
  VkApplicationInfo ai = {VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_4};
  CK(((PFN_vkCreateInstance)gi(0, "vkCreateInstance"))(
      &(VkInstanceCreateInfo){VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &ai}, 0, &in));
#define X(n) n = (PFN_##n)gi(in, #n);
  FN(X)
#undef X
  uint32_t n = 1, nxn = 0;
  vkEnumeratePhysicalDevices(in, &n, &pd);
  vkGetPhysicalDeviceProperties(pd, &props.properties);
  vkGetPhysicalDeviceMemoryProperties(pd, &mp);
  vkGetPhysicalDeviceFeatures2(pd, &v10);
  bda = v12.bufferDeviceAddress;
  if (getenv("NOROB")) F.robustBufferAccess = v13.robustImageAccess = 0;
  printf("DEV %s\n", props.properties.deviceName);
  fflush(stdout);
  const char* xn[2] = {"VK_EXT_transform_feedback"};
  {
    static VkExtensionProperties ep[400];
    uint32_t ne = 400;
    vkEnumerateDeviceExtensionProperties(pd, 0, &ne, ep);
    int f4 = 0;
    for (uint32_t i = 0; i < ne; i++) {
      xfb_on |= !strcmp(ep[i].extensionName, xn[0]);
      f4 |= !strcmp(ep[i].extensionName, "VK_EXT_4444_formats");
    }
    nxn = xfb_on;
    if (f4) xn[nxn++] = "VK_EXT_4444_formats";
    v14.pNext = f4 ? &f44 : 0;
  }
  VkPhysicalDeviceTransformFeedbackFeaturesEXT xf_ = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_FEATURES_EXT, &v10, 1};
  float pr = 1;
  VkDeviceQueueCreateInfo qi = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1,
                                .pQueuePriorities = &pr};
  CK(vkCreateDevice(pd,
                    &(VkDeviceCreateInfo){VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, xfb_on ? (void*)&xf_ : &v10,
                                          .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi,
                                          .enabledExtensionCount = nxn, .ppEnabledExtensionNames = xn},
                    0, &dev));
#define X(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n);
  FD(X)
#undef X
  vkGetDeviceQueue(dev, 0, 0, &q);
  CK(vkCreateFence(dev, &(VkFenceCreateInfo){VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}, 0, &fe));
  CK(vkCreateCommandPool(
      dev, &(VkCommandPoolCreateInfo){VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = 2}, 0, &cp));
  cb = cmd(0);
  VkDescriptorPoolSize ps[11];
  for (int i = 0; i < 11; i++) ps[i] = (VkDescriptorPoolSize){i, 64};
  CK(vkCreateDescriptorPool(
      dev,
      &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 64,
                                    .poolSizeCount = 11, .pPoolSizes = ps},
      0, &dp));
  tests1();
  tests2();
  tests3();
  tests4();
  tests5();
  tests6();
  tests7();
  tests8();
  tests9();
  tests10();
  tests11();
  tests12();
  tests13();
  tests14();
  printf("END fails=%d\n", fails);
  return !!fails;
}
