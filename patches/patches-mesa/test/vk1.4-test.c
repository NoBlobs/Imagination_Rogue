// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Thalles Campagnani
// Runs shaders on the GPU and checks the memory they wrote. See ../README.md, "Testing on a board".
// Environment: VKLIB = driver to load without the loader; V = show the first wrong values;
// PIPEROB=1 = robustness off in the device and on in the pipelines; PIPEROB=2 = the opposite, so the
// robustness tests must fail; LOST=1 = only make a page fault and check VK_ERROR_DEVICE_LOST;
// DRIFT=<seconds> = only compare the timestamps with the clock of the CPU without a pause.
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include "sh.h"
#define FN(X)                                                                                      \
  X(vkGetPhysicalDeviceMemoryProperties)                                                           \
  X(vkGetPhysicalDeviceFeatures2) X(vkGetPhysicalDeviceProperties) X(vkCreateDevice)               \
      X(vkGetPhysicalDeviceFormatProperties2)                                                      \
      X(vkEnumerateDeviceExtensionProperties) X(vkEnumeratePhysicalDevices) X(vkGetDeviceProcAddr) \
          X(vkGetPhysicalDeviceQueueFamilyProperties)
#define FD(X)                                                                                                \
  X(vkGetDeviceQueue)                                                                                        \
  X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkBindBufferMemory) X(            \
      vkMapMemory) X(vkCreateImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory)                     \
      X(vkCreateImageView) X(vkCreateBufferView) X(vkCreateDescriptorSetLayout) X(vkCreatePipelineLayout) X( \
          vkCreateDescriptorPool) X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets)                      \
          X(vkCreateShaderModule) X(vkCreateComputePipelines) X(vkCreateGraphicsPipelines) X(                \
              vkCreateRenderPass) X(vkCreateFramebuffer) X(vkCreateCommandPool) X(vkAllocateCommandBuffers)  \
              X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCmdPipelineBarrier) X(vkCmdBindPipeline) X(  \
                  vkCmdBindDescriptorSets) X(vkCmdPushConstants) X(vkCmdDispatch) X(vkCmdDispatchBase) X(vkCmdCopyBufferToImage) \
                  X(vkCmdCopyImageToBuffer) X(vkCmdBeginRenderPass) X(vkCmdEndRenderPass) X(vkCmdDraw)       \
                      X(vkCmdBindVertexBuffers) X(vkCmdExecuteCommands) X(vkCreateQueryPool)                 \
                          X(vkGetQueryPoolResults) X(vkResetQueryPool) X(vkCmdResetQueryPool)                \
                              X(vkCmdWriteTimestamp) X(vkCmdCopyQueryPoolResults) X(vkCmdCopyImage)          \
                                  X(vkCmdBeginRenderingKHR) X(vkCmdEndRenderingKHR)                          \
                                      X(vkCmdSetRenderingAttachmentLocationsKHR)                             \
                                          X(vkCmdSetRenderingInputAttachmentIndicesKHR)                      \
                                              X(vkCmdBindIndexBuffer) X(vkCmdCopyBuffer) X(vkCmdFillBuffer)  \
                                                  X(vkCmdDrawIndexed) X(vkBindBufferMemory2)                 \
                                                      X(vkQueueSubmit) X(vkQueueWaitIdle) X(vkCreateFence)   \
                                                          X(vkWaitForFences) X(vkResetFences)                \
                                                              X(vkGetBufferDeviceAddress) X(vkCreateSampler) \
                                                                  X(vkQueueBindSparse) X(vkDestroyBuffer)    \
                                                                      X(vkFreeMemory) X(vkCreateSemaphore)   \
                                                                          X(vkSignalSemaphore)               \
                                                                              X(vkGetSemaphoreCounterValue)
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
int main(void) {
  void* h = dlopen(getenv("VKLIB") ? getenv("VKLIB") : "libvulkan.so.1", RTLD_NOW);
  if (!h) {
    puts(dlerror());
    return 2;
  }
  PFN_vkGetInstanceProcAddr gi = (void*)dlsym(h, "vk_icdGetInstanceProcAddr");
  if (!gi) gi = (void*)dlsym(h, "vkGetInstanceProcAddr");
  VkInstance in;
  VkApplicationInfo ai = {VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_4};
  VkInstanceCreateInfo ici = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &ai};
  CK(((PFN_vkCreateInstance)gi(0, "vkCreateInstance"))(&ici, 0, &in));
#define X(n) n = (PFN_##n)gi(in, #n);
  FN(X)
#undef X
  uint32_t n = 1;
  vkEnumeratePhysicalDevices(in, &n, &pd);
  VkPhysicalDeviceProperties pp;
  vkGetPhysicalDeviceProperties(pd, &pp);
  vkGetPhysicalDeviceMemoryProperties(pd, &mp);
  static VkExtensionProperties ep[512];
  n = 512;
  vkEnumerateDeviceExtensionProperties(pd, 0, &n, ep);
  const char *want[] = {"VK_EXT_image_robustness",           "VK_EXT_pipeline_creation_cache_control",
                        "VK_EXT_pipeline_creation_feedback", "VK_KHR_maintenance6",
                        "VK_EXT_pipeline_robustness",        "VK_KHR_robustness2",
                        "VK_KHR_dynamic_rendering",          "VK_KHR_dynamic_rendering_local_read"},
             *ex[8];
  uint32_t ne = 0;
  int fbk = 0, m6 = 0;
  for (uint32_t i = 0; i < n; i++)
    for (int k = 0; k < 8; k++)
      if (!strcmp(ep[i].extensionName, want[k])) {
        ex[ne++] = want[k];
        if (k == 2) fbk = 1;
        if (k == 3) m6 = 1;
      }
  VkPhysicalDeviceDynamicRenderingLocalReadFeaturesKHR fl = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES_KHR};
  VkPhysicalDeviceDynamicRenderingFeatures fd = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES,
                                                 &fl};
  VkPhysicalDeviceMaintenance6FeaturesKHR f6 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_6_FEATURES_KHR,
                                                &fd};
  VkPhysicalDevicePipelineRobustnessFeaturesEXT fp = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_ROBUSTNESS_FEATURES_EXT, &f6};
  VkPhysicalDeviceRobustness2FeaturesEXT fr = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT,
                                               &fp};
  VkPhysicalDeviceVariablePointersFeatures fv = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VARIABLE_POINTERS_FEATURES,
                                                 &fr};
  VkPhysicalDevicePipelineCreationCacheControlFeatures fc = {
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_CREATION_CACHE_CONTROL_FEATURES, &fv};
  VkPhysicalDeviceImageRobustnessFeatures fi = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_ROBUSTNESS_FEATURES,
                                                &fc};
  VkPhysicalDeviceVulkan12Features f12 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &fi};
  VkPhysicalDeviceFeatures2 f2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f12};
  vkGetPhysicalDeviceFeatures2(pd, &f2);
  bda = f12.bufferDeviceAddress;
  int pr0 = getenv("PIPEROB") ? atoi(getenv("PIPEROB")) : 0;
  static VkPipelineRobustnessCreateInfo pri = {
      VK_STRUCTURE_TYPE_PIPELINE_ROBUSTNESS_CREATE_INFO, 0, 1, 1, 1, 1};
  if (pr0 && !fp.pipelineRobustness) {
    puts("SKIP pipelineRobustness is off");
    return 0;
  }
  int ria = fi.robustImageAccess;
  if (!ne) f12.pNext = 0;
  if (pr0) prn = &pri;
  if (pr0 == 1) {
    f2.features.robustBufferAccess = 0;
    fi.robustImageAccess = 0;
    pri.storageBuffers = pri.uniformBuffers = pri.vertexInputs =
        VK_PIPELINE_ROBUSTNESS_BUFFER_BEHAVIOR_ROBUST_BUFFER_ACCESS;
    pri.images = VK_PIPELINE_ROBUSTNESS_IMAGE_BEHAVIOR_ROBUST_IMAGE_ACCESS;
  }
  if (pr0 == 2) ria = 0;
  printf(
      "DEV %s bda=%d robustImage=%d cacheControl=%d feedback=%d robustBuffer=%d vmm=%d varptr=%d maint6=%d "
      "pipeRobust=%d\n",
      pp.deviceName, bda, ria, fc.pipelineCreationCacheControl, fbk, f2.features.robustBufferAccess,
      f12.vulkanMemoryModel, fv.variablePointers, f6.maintenance6, fp.pipelineRobustness);
  float pr = 1;
  uint32_t nfam = 4;
  VkQueueFamilyProperties qf[4];
  vkGetPhysicalDeviceQueueFamilyProperties(pd, &nfam, qf);
  VkDeviceQueueCreateInfo qi[2] = {
      {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &pr},
      {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = 1, .queueCount = 1,
       .pQueuePriorities = &pr}};
  VkDeviceCreateInfo di = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                           &f2,
                           .queueCreateInfoCount = nfam > 1 ? 2 : 1,
                           .pQueueCreateInfos = qi,
                           .enabledExtensionCount = ne,
                           .ppEnabledExtensionNames = ex};
  CK(vkCreateDevice(pd, &di, 0, &dev));
#define X(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n);
  FD(X)
#undef X
  vkGetDeviceQueue(dev, 0, 0, &q);
  CK(vkCreateFence(dev, &(VkFenceCreateInfo){VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}, 0, &fe));
  VkCommandPool cp;
  CK(vkCreateCommandPool(
      dev, &(VkCommandPoolCreateInfo){VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = 2}, 0, &cp));
  CK(vkAllocateCommandBuffers(
      dev, &(VkCommandBufferAllocateInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, cp, 0, 1}, &cb));
  VkDescriptorType ty[] = {7, 7, 7, 5, 4, 3, 3, 2, 2};
  VkDescriptorSetLayoutBinding lb[9];
  for (int i = 0; i < 9; i++)
    lb[i] = (VkDescriptorSetLayoutBinding){i, ty[i], 1,
                                           VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_FRAGMENT_BIT};
  VkDescriptorSetLayout dl;
  CK(vkCreateDescriptorSetLayout(
      dev,
      &(VkDescriptorSetLayoutCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                         .bindingCount = 9, .pBindings = lb},
      0, &dl));
  VkPushConstantRange rg = {VK_SHADER_STAGE_ALL, 0, sizeof pc};
  CK(vkCreatePipelineLayout(dev,
                            &(VkPipelineLayoutCreateInfo){
                                VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1,
                                .pSetLayouts = &dl, .pushConstantRangeCount = 1, .pPushConstantRanges = &rg},
                            0, &pl));
  VkDescriptorPoolSize ps[] = {{7, 3}, {5, 1}, {4, 1}, {3, 2}, {2, 2}};
  VkDescriptorPool dp;
  CK(vkCreateDescriptorPool(dev,
                            &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                                          .maxSets = 1, .poolSizeCount = 5, .pPoolSizes = ps},
                            0, &dp));
  CK(vkAllocateDescriptorSets(
      dev,
      &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp,
                                     .descriptorSetCount = 1, .pSetLayouts = &dl},
      &ds));
  Buf o = buf(65536, 0, 0), D = buf(65536, 0, 0), F = buf(65536, 0, 0), st = buf(65536, 0, 0),
      tb = buf(256, 65536, 5);
  VkBufferView tv;
  CK(vkCreateBufferView(dev,
                        &(VkBufferViewCreateInfo){VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO, .buffer = tb.b,
                                                  .format = VK_FORMAT_R32_UINT, .range = 256},
                        0, &tv));
  VkImageView v[4];
  VkImage im[4];
  im[0] = img(VK_FORMAT_R32_UINT, 1, 1, 8, VK_IMAGE_VIEW_TYPE_2D, &v[0]);
  im[1] = img(VK_FORMAT_R32_UINT, 4, 1, 8, VK_IMAGE_VIEW_TYPE_2D_ARRAY, &v[1]);
  im[2] = img(VK_FORMAT_R32_UINT, 1, 3, 6, VK_IMAGE_VIEW_TYPE_2D, &v[2]);
  im[3] = img(VK_FORMAT_R32_UINT, 4, 1, 6, VK_IMAGE_VIEW_TYPE_2D_ARRAY, &v[3]);
  VkDescriptorBufferInfo bi[] = {{o.b, 0, VK_WHOLE_SIZE}, {D.b, 0, VK_WHOLE_SIZE}, {F.b, 0, VK_WHOLE_SIZE}};
  VkDescriptorImageInfo ii[4];
  for (int i = 0; i < 4; i++) ii[i] = (VkDescriptorImageInfo){0, v[i], VK_IMAGE_LAYOUT_GENERAL};
  VkWriteDescriptorSet w[9];
  for (int i = 0; i < 9; i++)
    w[i] = (VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                  0,
                                  ds,
                                  i,
                                  0,
                                  1,
                                  ty[i],
                                  i > 4 ? &ii[i - 5] : 0,
                                  i < 3 ? &bi[i] : 0,
                                  i == 3 || i == 4 ? &tv : 0};
  vkUpdateDescriptorSets(dev, 9, w, 0, 0);
  char d[900];
  int bad, k;
  if (getenv("LOST")) {
    pc.a = 0x4200001000ull;
    begin();
    disp(COMP(bad_comp), 4, 1);
    bar();
    CK(vkEndCommandBuffer(cb));
    VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
    VkResult r1 = vkQueueSubmit(q, 1, &si, fe), r2 = vkWaitForFences(dev, 1, &fe, 1, 20000000000ull),
             r3 = vkQueueSubmit(q, 1, &si, 0), r4 = vkQueueWaitIdle(q);
    sprintf(d, "submit=%d wait=%d next submit=%d idle=%d (lost is -4)", r1, r2, r3, r4);
    res("device-lost", r2 != VK_ERROR_DEVICE_LOST || r3 != VK_ERROR_DEVICE_LOST, d);
    return fails;
  }
  // images: general layout, sampled ones filled from a buffer
  for (int l = 0; l < 4; l++)
    for (int i = 0; i < 256; i++) st.p[l * 256 + i] = l * 1000 + i + 1;
  begin();
  VkImageMemoryBarrier ib[4];
  for (int i = 0; i < 4; i++)
    ib[i] = (VkImageMemoryBarrier){
        VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0, 0x18000, 0, 1, -1u, -1u, im[i], {1, 0, 3, 0, 4}};
  ib[0].subresourceRange.levelCount = ib[1].subresourceRange.levelCount = ib[3].subresourceRange.levelCount =
      1;
  ib[0].subresourceRange.layerCount = ib[2].subresourceRange.layerCount = 1;
  vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 4, ib);
  VkBufferImageCopy bc[3] = {{0, 0, 0, {1, 0, 0, 1}, {0}, {16, 16, 1}},
                             {1024, 0, 0, {1, 1, 0, 1}, {0}, {8, 8, 1}},
                             {2048, 0, 0, {1, 2, 0, 1}, {0}, {4, 4, 1}}},
                    ba = {0, 0, 0, {1, 0, 0, 4}, {0}, {16, 16, 1}};
  vkCmdCopyBufferToImage(cb, st.b, im[2], 1, 3, bc);
  vkCmdCopyBufferToImage(cb, st.b, im[3], 1, 1, &ba);
  bar();
  disp(COMP(img_fill_comp), 16, 16);
  end();
  // 1: pointers
  if (bda) {
    float* f = (float*)D.p;
    for (int i = 0; i < 200; i++) f[i] = i;
    pc.a = D.a;
    run(COMP(bda_mat_comp), 1, 1);
    bad = o.p[0] + (o.p[1] != 1);
    for (int i = 0; i < 72; i++) bad += f[i] != i + 100;
    for (int i = 0; i < 3; i++)
      for (int c = 0; c < 2; c++)
        for (int r = 0; r < 4; r++) {
          int at = 72 + i * 8 + c * 4 + r;
          bad += f[at] != (r < 3 ? (i * 4 + 3) * 6 + r * 2 + c + 100 : at);
        }
    for (int i = 96; i < 200; i++) bad += f[i] != i;
    sprintf(d, "row-major mat2x3[3][4] read+write through a pointer, %d wrong", bad);
    res("bda-mat", bad, d);
    int off[40];
    uint32_t sum = 0;
    for (int i = 0; i < 40; i++) off[i] = (i * 37 % 40) * 16;
    for (int i = 0; i < 40; i++) {
      uint64_t nx = i < 39 ? D.a + off[i + 1] * 4 : 0;
      D.p[off[i]] = nx;
      D.p[off[i] + 1] = nx >> 32;
      D.p[off[i] + 2] = i * i + 1;
      sum += i * i + 1;
    }
    pc.a = D.a + off[0] * 4;
    run(COMP(bda_list_comp), 64, 1);
    bad = 0;
    for (int i = 0; i < 256; i++) bad += o.p[i] != sum + i;
    sprintf(d, "list of 40 nodes from 256 invocations, %d wrong", bad);
    res("bda-list", bad, d);
    memset(D.p, 0, 65536);
    memset(F.p, 0, 65536);
    pc.a = D.a;
    pc.b = F.a;
    run(COMP(bda_atomic_comp), 128, 1);
    uint32_t xr = 0;
    for (int i = 0; i < 1024; i++) xr ^= i;
    bad = 0;
    for (int i = 0; i < 4; i++) bad += D.p[i] != 256;
    bad += D.p[4] != 1023;
    bad += D.p[5] != xr;
    bad += D.p[6] != 1024;
    for (int i = 0; i < 1024; i++) bad += (D.p[16 + i] != i + 1) + (F.p[i] != i * 3 + 1);
    sprintf(d, "add/max/xor and array writes from 1024 invocations, %d wrong", bad);
    res("bda-atomic", bad, d);
  } else
    puts("SKIP bda-*        bufferDeviceAddress is off");
  // 2: message passing, Vulkan memory model
  for (int k = 0; k < 2; k++) {
    if (k && !bda) continue;
    VkPipeline p = k ? COMP(coh_bda_comp) : COMP(coh_ssbo_comp);
    int c[5] = {0};
    for (int it = 0; it < 60; it++) {
      memset(o.p, 0, 4096);
      memset(D.p, 0, 65536);
      memset(F.p, 0, 65536);
      pc.a = D.a;
      pc.n = it & 1;
      pc.m = (it / 2 % 10) * 60;
      run(p, 960, 1);
      for (int i = 0; i < 960; i++)
        if ((i & 1) != (it & 1)) c[o.p[i] < 5 ? o.p[i] : 0]++;
    }
    sprintf(d, "stale=%d seen-after-wait=%d already-there=%d no-flag=%d other=%d", c[4], c[3], c[2], c[1],
            c[0]);
    res(k ? "coherent-bda" : "coherent-ssbo", c[4] + c[0], d);
  }
  // 3: texel buffers, 64 elements, memory after the buffer must not change
  memset(o.p, 0, 65536);
  for (int i = 0; i < 16384; i++) tb.p[i] = 5 + (i < 64 ? i : 0);
  run(COMP(rob_tb_comp), 192, 1);
  int inb = 0, ld = 0, out = 0;
  for (int i = 0; i < 64; i++)
    inb += (tb.p[i] != 6 + i) + (o.p[i] != 5 + i) + (o.p[256 + i] < 5 + i || o.p[256 + i] > 6 + i) +
           (o.p[512 + i] != 5 + i);
  for (int i = 64; i < 16384; i++) out += tb.p[i] != 5;
  for (int i = 64; i < 192; i++) ld += (o.p[i] != 0) + (o.p[256 + i] != 0);
  sprintf(d, "in-bounds wrong=%d, out-of-bounds: changed words=%d non-zero loads=%d", inb, out, ld);
  res("texel-buffer", inb + out + ld, d);
  // 4: images
  if (ria) {
    memset(o.p, 0, 65536);
    run(COMP(rob_img_comp), 32, 32);
    int b[6] = {0};
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++) {
        int i = y * 32 + x, px = x - 8, py = y - 8, l = (x + y) % 6, lod = x % 3, s = 16 >> lod;
        int ok = px >= 0 && py >= 0 && px < 16 && py < 16;
        uint32_t t = py * 16 + px + 1;
        b[0] += o.p[i] != (ok ? t : 0);
        b[1] += o.p[1024 + i] != (ok && l < 4 ? t + l * 1000 : 0);
        uint32_t e = px >= 0 && py >= 0 && px < s && py < s ? (lod == 0   ? t
                                                               : lod == 1 ? 1001 + py * 8 + px
                                                                          : 2001 + py * 4 + px)
                                                            : 0;
        b[2] += o.p[2048 + i] != e;
        int qx = px + 2, qy = py - 1;
        e = qx >= 0 && qy >= 0 && qx < 8 && qy < 8 ? 1001 + qy * 8 + qx : 0;
        b[3] += o.p[3072 + i] != e;
        b[4] += o.p[4096 + i] != (ok && l < 4 ? t + l * 1000 : 0);
        b[5] += o.p[5120 + i] != 0;
      }
    sprintf(d, "wrong: storage=%d array=%d fetch-lod=%d fetch-offset=%d fetch-array=%d atomic-return=%d",
            b[0], b[1], b[2], b[3], b[4], b[5]);
    res("robust-image", b[0] + b[1] + b[2] + b[3] + b[4] + b[5], d);
    memset(o.p, 0, 65536);
    run(COMP(img_read_comp), 16, 16);
    bad = 0;
    for (int i = 0; i < 256; i++) {
      bad += o.p[i] != i + 1;
      for (int l = 0; l < 4; l++) bad += o.p[256 * (l + 1) + i] != l * 1000 + i + 1;
    }
    sprintf(d, "%d of 1280 texels changed by out-of-bounds writes and atomics", bad);
    res("image-intact", bad, d);
  } else
    puts("SKIP robust-image  robustImageAccess is off");
  // 4b: barriers of work-groups with many tasks and many registers. If a task has to wait for the registers of
  // another one that waits for it at the barrier, the GPU hangs
  {
    static const int sizes[] = {64, 128, 192, 256}, live[] = {4, 12, 16, 26, 40, 64, 96};
    VkPipeline ps[4][7];
    int groups = 0, mixed = 0;
    double us = 0;
    bad = 0;
    for (int i = 0; i < 16384; i++) D.p[i] = i * 2654435761u;
    for (int a = 0; a < 4; a++)
      for (int b = 0; b < 7; b++) {
        int spec[2] = {sizes[a], live[b]}, ng = 16384 / sizes[a];
        VkSpecializationMapEntry se[2] = {{0, 0, 4}, {1, 4, 4}};
        VkSpecializationInfo si = {2, se, sizeof spec, spec};
        VkComputePipelineCreateInfo ci = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                                          .flags = VK_PIPELINE_CREATE_DISPATCH_BASE_BIT,
                                          .stage = stg(VK_SHADER_STAGE_COMPUTE_BIT, barrier_comp,
                                                       sizeof barrier_comp),
                                          .layout = pl};
        ci.stage.pSpecializationInfo = &si;
        CK(vkCreateComputePipelines(dev, 0, 1, &ci, 0, &ps[a][b]));
        memset(o.p, 0, 65536);
        begin();
        // without a barrier between them, so that the work-groups of many jobs meet
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, ps[a][b]);
        for (int i = 0; i < 40; i++) vkCmdDispatch(cb, ng, 1, 1);
        uint64_t t = raw();
        end();
        us += (raw() - t) / 1e3;
        groups += 40 * ng;
        for (int i = 0; i < ng * sizes[a]; i++) {
          uint32_t x = i / sizes[a] * sizes[a] + sizes[a] - 1 - i % sizes[a];
          for (int j = 0; j < live[b]; j++) x = x * 31 + D.p[(i * 7 + j * 13) & 16383];
          for (int j = i / 32 * 5 & 15; j; j--) x = x * 33 + D.p[x & 16383];
          bad += o.p[i] != x;
        }
      }
    // four different shaders at the same time, each one with a quarter of the output
    for (int r = 0; r < 60; r++) {
      int a[4], b[4];
      for (int k = 0; k < 4; k++) {
        uint32_t x = (r * 4 + k + 1) * 2654435761u;
        a[k] = (int[]){0, 1, 3, 3}[x >> 30];
        b[k] = (x >> 8) % 7;
      }
      // one that needs all of the registers beside small ones: these hung the BXE-2-32 in a few rounds
      if (r < 20) {
        a[0] = a[2] = 3;
        a[1] = a[3] = 1;
        b[0] = b[2] = 5;
        b[1] = b[3] = 2;
      } else if (r < 30) {
        a[0] = a[1] = a[3] = 3;
        a[2] = 1;
        b[0] = b[3] = 6;
        b[1] = 0;
        b[2] = 1;
      }
      memset(o.p, 0, 65536);
      begin();
      for (int i = 0; i < 80; i++) {
        int k = i & 3, ng = 4096 / sizes[a[k]];
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, ps[a[k]][b[k]]);
        vkCmdDispatchBase(cb, k * ng, 0, 0, ng, 1, 1);
        mixed += ng;
      }
      end();
      for (int i = 0; i < 16384; i++) {
        int sz = sizes[a[i / 4096]], n = live[b[i / 4096]];
        uint32_t x = i / sz * sz + sz - 1 - i % sz;
        for (int j = 0; j < n; j++) x = x * 31 + D.p[(i * 7 + j * 13) & 16383];
        for (int j = i / 32 * 5 & 15; j; j--) x = x * 33 + D.p[x & 16383];
        bad += o.p[i] != x;
      }
    }
    sprintf(d, "%d work-groups of 64 to 256 with 4 to 96 values at the barrier in %.0f ms, and %d of mixed "
            "shaders, %d wrong", groups, us / 1e3, mixed, bad);
    res("barrier-regs", bad, d);
  }
  // 4c: copies of blocks: the layers, rows and slices of the buffer are in blocks, not in texels
  {
    static const struct {
      VkFormat f;
      int bw, bh, bs;
    } bf[] = {{VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK, 4, 4, 8},
              {VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK, 4, 4, 16},
              {VK_FORMAT_ASTC_6x5_UNORM_BLOCK, 6, 5, 16}};
    int cases = 0;
    bad = 0;
    for (int f = 0; f < 3; f++)
      for (int lin = 0; lin < 2; lin++)
        for (int sz = 0; sz < 2; sz++)
          for (int pad = 0; pad < 2; pad++) {
            const int W = sz ? 53 : 240, H = sz ? 37 : 120, L = lin ? 1 : 3, bw = bf[f].bw, bh = bf[f].bh;
            const int rb = (W + bw - 1) / bw + pad * 3, hb = (H + bh - 1) / bh + pad * 2, bs = bf[f].bs;
            const int size = rb * hb * L * bs;
            VkImageCreateInfo ci = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                                    .imageType = VK_IMAGE_TYPE_2D,
                                    .format = bf[f].f,
                                    .extent = {W, H, 1},
                                    .mipLevels = 1,
                                    .arrayLayers = L,
                                    .samples = 1,
                                    .tiling = lin,
                                    .usage = 3};
            VkFormatProperties2 fp2 = {VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2};
            vkGetPhysicalDeviceFormatProperties2(pd, bf[f].f, &fp2);
            if (!((lin ? fp2.formatProperties.linearTilingFeatures
                       : fp2.formatProperties.optimalTilingFeatures) &
                  VK_FORMAT_FEATURE_TRANSFER_DST_BIT))
              continue;
            VkImage i2;
            VkMemoryRequirements mr;
            VkDeviceMemory m;
            CK(vkCreateImage(dev, &ci, 0, &i2));
            vkGetImageMemoryRequirements(dev, i2, &mr);
            CK(vkAllocateMemory(dev,
                                &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size,
                                                        mt(mr.memoryTypeBits, 0)},
                                0, &m));
            CK(vkBindImageMemory(dev, i2, m, 0));
            Buf from = buf(size, 0, 0), to = buf(size, 0, 0xa5a5a5a5);
            for (int i = 0; i < size / 4; i++) from.p[i] = (i + f) * 2654435761u;
            VkBufferImageCopy r = {0, pad ? rb * bw : 0, pad ? hb * bh : 0, {1, 0, 0, L}, {0}, {W, H, 1}};
            VkImageMemoryBarrier b = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0, 0x18000, 0, 1, -1u, -1u,
                                      i2, {1, 0, 1, 0, L}};
            begin();
            vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 1, &b);
            vkCmdCopyBufferToImage(cb, from.b, i2, 1, 1, &r);
            bar();
            vkCmdCopyImageToBuffer(cb, i2, 1, to.b, 1, &r);
            end();
            for (int i = 0; i < size / 4; i++) {
              int e = i * 4 / bs, in = e % rb < rb - pad * 3 && e / rb % hb < hb - pad * 2;
              bad += to.p[i] != (in ? from.p[i] : 0xa5a5a5a5);
            }
            cases++;
          }
    sprintf(d, "%d copies of ETC2 and ASTC with layers, padding and linear images, %d wrong words", cases,
            bad);
    res("block-copy", bad || !cases, d);
  }
  if (fv.variablePointers) {
    for (int i = 0; i < 16384; i++) {
      D.p[i] = i;
      F.p[i] = i + 5000;
      o.p[i] = 0;
    }
    run(COMP(varptr_spv), 64, 1);
    int e[8] = {0};
    for (int i = 0; i < 64; i++) {
      uint32_t b = i & 1 ? 0 : 5000;
      e[0] += o.p[i] != b + i;
      e[1] += o.p[64 + i] != b + i + 512;
      e[2] += o.p[128 + i] != b + i + 1000;
      e[3] += o.p[192 + i] != 2428;
      e[4] += o.p[256 + i] != (i & 1);
      e[5] += o.p[320 + i] != 512;
      e[6] += o.p[384 + i] != (i & 1 ? 200 : 300);
      e[7] += o.p[448 + i] != b + i + 1000;
      bad = 0;
    }
    for (int i = 0; i < 16384; i++) {
      bad += D.p[i] != (i == 200 ? 232 : i < 64 && (i & 1) ? i + 1000 : i);
      bad += F.p[i] != 5000 + (i == 200 ? 232 : i < 64 && !(i & 1) ? i + 1000 : i);
    }
    int t = bad;
    for (int i = 0; i < 8; i++) t += e[i];
    sprintf(d, "select=%d element=%d block=%d loop=%d equal=%d diff=%d shared=%d variable=%d buffers=%d",
            e[0], e[1], e[2], e[3], e[4], e[5], e[6], e[7], bad);
    res("var-pointers", t, d);
  } else
    puts("SKIP var-pointers  variablePointers is off");
  if (f12.shaderInt8 && f2.features.shaderInt16) {
    int8_t* a8 = (int8_t*)D.p;
    int16_t* a16 = (int16_t*)(a8 + 1024);
    uint8_t* w8 = (uint8_t*)(a16 + 1024);
    uint16_t* w16 = (uint16_t*)(w8 + 1024);
    uint8_t* v3 = (uint8_t*)(w16 + 1024);
    uint32_t rn = 12345;
    memset(D.p, 0xAA, 65536);
    memset(o.p, 0, 65536);
    for (int i = 0; i < 1024; i++) {
      rn = rn * 1664525 + 1013904223;
      a8[i] = rn >> 13;
      a16[i] = rn >> 9;
      F.p[i] = rn;
      if (i % 11 == 0) a8[i] = i % 2 ? -128 : 0;
    }
    run(COMP(small_comp), 8, 1);
    int *R = (int*)o.p, bk[43] = {0};
    bad = 0;
    for (int g = 0; g < 8; g++)
      for (int l = 0; l < 32; l++) {
        int i = g * 32 + l;
        int8_t x = a8[i], y = a8[i + 256];
        int16_t p = a16[i], q2 = a16[i + 256];
        uint8_t ux = x, uy = y;
        uint16_t up = p, uq = q2;
        int e[43];
        int n = (l + 5) % 32, m = g * 32 + n;
#define A8(k) a8[g * 32 + (k)]
#define A16(k) a16[g * 32 + (k)]
        e[0] = (int8_t)(x + y);
        e[1] = (int8_t)(x * y);
        e[2] = (int8_t)(x - y);
        e[3] = (uint8_t)(ux + uy);
        e[4] = (uint8_t)(ux + uy);
        e[5] = p;
        e[6] = (int16_t)(p * q2);
        e[7] = (uint16_t)(up - uq);
        e[8] = (x < y) | (ux < uy) << 1 | (p < q2) << 2 | (up < uq) << 3 | (x == y) << 4;
        e[9] = x < y ? x : y;
        e[10] = ux > uy ? ux : uy;
        e[11] = y ? (int8_t)(x / y) : 1;
        if (x == -128 && y == -1) e[11] = R[i * 48 + 11];
        e[12] = uq ? up % uq : 1;
        e[13] = (int8_t)(x << (l & 7));
        e[14] = x >> (l & 7);
        e[15] = ux >> (l & 7);
        e[16] = p >> (l & 15);
        e[17] = (int8_t)~x ^ (uint16_t)(up & uq);
        e[18] = x * 2 + uq;
        e[19] = (int8_t)(int)((float)(l - 16) * 3.7f);
        e[20] = (uint16_t)(int)((float)i * 100.5f);
        e[21] = x + ux;
        e[22] = p == -32768 ? R[i * 48 + 22] : p < 0 ? -p : p;
        e[23] = (x > 0) - (x < 0) - (int8_t)-y;
        uint32_t pk = up | (uint32_t)uq << 16;
        e[24] = pk;
        e[25] = (pk & 255) + (pk >> 8 & 255) * 3 + (pk >> 16 & 255) * 5 + (pk >> 24) * 7;
        e[26] = __builtin_bswap32(pk);
        e[27] = (int)(F.p[i] & 0xffff) - (int)(F.p[i] >> 16);
        int8_t ac = x;
        for (int j = 0; j < (l & 7) + 2; j++) ac = ac & 1 ? ac + y : ac * 3;
        e[28] = ac;
        int16_t ar[24];
        for (int j = 0; j < 24; j++) ar[j] = p + j * j;
        ar[l * 7 % 24] = q2;
        e[29] = 0;
        for (int j = 0; j < 24; j += 3) e[29] += ar[(j + l) % 24];
        int16_t bb[3] = {a16[m], a16[m + 256], a16[m] ^ a16[m + 256]};
        e[30] = (uint8_t)(a8[m] + n);
        e[31] = a8[m] + bb[1] * 2 + bb[n % 3] + (uint8_t)a8[m + 256] * 5;
        e[32] = (uint8_t)((uint8_t)a8[m + 256] ^ n);
        int16_t ad = 0;
        uint8_t mn = 255, xs = 0;
        int8_t mx = -128, mu = 1;
        int eq = 1;
        for (int j = 0; j < 32; j++) {
          ad += A16(j);
          if ((uint8_t)A8(j) < mn) mn = A8(j);
          if (A8(j) > mx) mx = A8(j);
          mu *= A8(j) | 1;
          eq &= A8(j) == A8(0);
          if (j < l) xs += j + 1;
        }
        e[33] = ad;
        e[34] = mn;
        e[35] = mx;
        e[36] = a8[g * 32 + 256];
        e[37] = (uint16_t)a16[g * 32 + l * 3 % 32 + 256];
        e[38] = xs;
        e[39] = 1 | eq << 1;
        e[40] = mu;
        e[41] = (uint8_t)a8[i + (l & 3)];
        e[42] = (uint8_t)(a8[i] + a8[i + 3]);
        for (int k = 0; k < 43; k++)
          if (R[i * 48 + k] != e[k]) {
            bad++;
            bk[k]++;
            if (getenv("V") && bk[k] < 3)
              printf("  small op %d i=%d x=%d y=%d p=%d q=%d l=%d got %d expected %d\n", k, i, x, y, p, q2, l,
                     R[i * 48 + k], e[k]);
          }
        bk[0] += 0;
        int e8 = w8[i] != (uint8_t)(i * 7 + 3), e16 = w16[i] != (uint16_t)(i * 777 + 5),
            ec = w8[512 + i] != ux,
            ev = v3[i * 4 + 1] != (uint8_t)(i + 1) || v3[i * 4 + 3] != 0xAA ||
                 v3[i * 4] != (i & 1 ? 0xAA : ux) || v3[i * 4 + 2] != (i & 1 ? 0xAA : uy);
        bad += e8 + e16 + ec + ev;
        if (getenv("V") && (e8 || e16 || ec || ev) && i < 4)
          printf("  small store i=%d: %d %d %d %d\n", i, e8, e16, ec, ev);
      }
    for (int i = 256; i < 512; i++) bad += w8[i] != 0xAA;
    for (int i = 256; i < 1024; i++) bad += w16[i] != 0xAAAA;
    k = snprintf(d, sizeof d, "43 operations x 256 invocations and packed stores: %d wrong;", bad);
    for (int j = 0; j < 43; j++)
      if (bk[j] && k < 250) k += snprintf(d + k, sizeof d - k, " op%d:%d", j, bk[j]);
    res("small-ints", bad, d);
    if (bda) {
      uint8_t *c1 = (uint8_t*)D.p, *c2 = (uint8_t*)F.p;
      for (int i = 0; i < 16384; i++) {
        D.p[i] = i * 2654435761u;
        F.p[i] = 0x55555555;
      }
      pc.a = D.a;
      pc.b = F.a;
      run(COMP(small_bda_comp), 32, 1);
      bad = 0;
      for (int i = 0; i < 1024; i++)
        bad += (c2[i] != (uint8_t)(c1[i] + 1)) +
               (((uint16_t*)(c2 + 4096))[i] != (uint16_t)(((uint16_t*)(c1 + 4096))[i] * 3));
      for (int i = 1024; i < 4096; i++) bad += c2[i] != 0x55;
      sprintf(d, "8 and 16-bit pointers: %d wrong", bad);
      res("small-bda", bad, d);
    }
  } else
    puts("SKIP small-ints    8 and 16-bit integers are off");
  // 5: graphics
  VkImageView cv;
  VkImage ci = img(VK_FORMAT_R8G8B8A8_UNORM, 1, 1, 0x11, VK_IMAGE_VIEW_TYPE_2D, &cv);
  VkAttachmentDescription ad = {
      0, VK_FORMAT_R8G8B8A8_UNORM, 1, 1, 0, 2, 1, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
  VkAttachmentReference ar = {0, VK_IMAGE_LAYOUT_GENERAL};
  VkSubpassDescription sd = {.colorAttachmentCount = 1, .pColorAttachments = &ar};
  VkRenderPass rp;
  CK(vkCreateRenderPass(
      dev,
      &(VkRenderPassCreateInfo){VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 1,
                                .pAttachments = &ad, .subpassCount = 1, .pSubpasses = &sd},
      0, &rp));
  VkFramebuffer fb;
  CK(vkCreateFramebuffer(
      dev,
      &(VkFramebufferCreateInfo){VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = rp,
                                 .attachmentCount = 1, .pAttachments = &cv, .width = 64, .height = 64,
                                 .layers = 1},
      0, &fb));
  VkClearValue clr = {0};
  VkRenderPassBeginInfo rb = {
      VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, 0, rp, fb, {{0, 0}, {64, 64}}, 1, &clr};
  for (int g = 0; g < 2; g++) {
    if (!g && !bda) {
      puts("SKIP helper        bufferDeviceAddress is off");
      continue;
    }
    VkPipelineShaderStageCreateInfo ss[2];
    if (g) {
      ss[0] = stg(1, attr_vert, sizeof attr_vert);
      ss[1] = stg(16, attr_frag, sizeof attr_frag);
    } else {
      ss[0] = stg(1, tri_vert, sizeof tri_vert);
      ss[1] = stg(16, helper_frag, sizeof helper_frag);
    }
    VkVertexInputBindingDescription vb = {0, 16, 0};
    VkVertexInputAttributeDescription va = {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0};
    VkPipelineVertexInputStateCreateInfo vi = {
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, .vertexBindingDescriptionCount = g,
        .pVertexBindingDescriptions = &vb, .vertexAttributeDescriptionCount = g,
        .pVertexAttributeDescriptions = &va};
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
                                               .rasterizationSamples = 1};
    VkPipelineColorBlendAttachmentState bs = {.colorWriteMask = 15};
    VkPipelineColorBlendStateCreateInfo cs = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                              .attachmentCount = 1, .pAttachments = &bs};
    VkGraphicsPipelineCreateInfo gp = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                                       .stageCount = 2,
                                       .pNext = prn,
                                       .pStages = ss,
                                       .pVertexInputState = &vi,
                                       .pInputAssemblyState = &ia,
                                       .pViewportState = &vs,
                                       .pRasterizationState = &rs,
                                       .pMultisampleState = &ms,
                                       .pColorBlendState = &cs,
                                       .layout = pl,
                                       .renderPass = rp};
    VkPipeline p;
    CK(vkCreateGraphicsPipelines(dev, 0, 1, &gp, 0, &p));
    int cov = 0, hw = 0, miss = 0, dbl = 0;
    Buf vbuf = {0};
    if (g) {
      vbuf = buf(48, 65536, 0x42280000);
      for (int i = 0; i < 12; i++) ((float*)vbuf.p)[i] = i + 1;
    }
    for (int it = 0; it < (g ? 1 : 16); it++) {
      memset(D.p, 0, 65536);
      memset(F.p, 0, 65536);
      memset(o.p, 0, 65536);
      pc.a = D.a;
      pc.b = F.a;
      float an = it * 0.39f;
      float t[6] = {-.9f * cosf(an), -.9f * sinf(an),       .9f * cosf(an),
                    .9f * sinf(an),  .9f * cosf(an + .12f), .9f * sinf(an + .12f)};
      memcpy(pc.p, t, sizeof t);
      begin();
      vkCmdBeginRenderPass(cb, &rb, 0);
      vkCmdBindPipeline(cb, 0, p);
      vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_ALL, 0, sizeof pc, &pc);
      if (g) vkCmdBindVertexBuffers(cb, 0, 1, &vbuf.b, &(VkDeviceSize){0});
      vkCmdDraw(cb, g ? 12 : 3, 1, 0, 0);
      vkCmdEndRenderPass(cb);
      bar();
      VkBufferImageCopy cc = {0, 0, 0, {1, 0, 0, 1}, {0}, {64, 64, 1}};
      vkCmdCopyImageToBuffer(cb, ci, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, st.b, 1, &cc);
      end();
      if (!g)
        for (int i = 0; i < 4096; i++) {
          int c = (st.p[i] & 255) > 0;
          cov += c;
          hw += !c && (D.p[i] || F.p[i]);
          miss += c && !D.p[i];
          dbl += c && F.p[i] != 1;
        }
    }
    if (!g) {
      sprintf(d, "16 thin triangles, %d pixels: uncovered pixels written=%d, missing=%d, atomics not 1=%d",
              cov, hw, miss, dbl);
      res("helper", !cov || hw || miss || dbl, d);
    } else {
      float* f = (float*)o.p;
      bad = f[0] != 1 || f[3] != 4;
      int k = snprintf(d, sizeof d, "first triangle, then three out of bounds:");
      for (int i = 0; i < 4; i++) {
        float* a = f + i * 4;
        int zero = !a[0] && !a[1] && !a[2] && (a[3] == 0 || a[3] == 1), inb = 0;
        for (int j = 0; j < 3; j++) inb |= !memcmp(a, (float*)vbuf.p + j * 4, 16);
        if (f[64 + i * 4] != 1 || !(zero || inb)) bad++;
        k += snprintf(d + k, sizeof d - k, " %s(%g %g %g %g)", f[64 + i * 4] == 1 ? "" : "not-run", a[0],
                      a[1], a[2], a[3]);
      }
      res("vertex-attr", bad, d);
      for (int i = 0; i < 4; i++)
        printf("PASS  info tri %d: smooth (%g %g %g %g) flat-from-index (%g %g %g %g)\n", i, f[128 + i * 4],
               f[129 + i * 4], f[130 + i * 4], f[131 + i * 4], f[192 + i * 4], f[193 + i * 4], f[194 + i * 4],
               f[195 + i * 4]);
    }
  }
  if (m6 && f6.maintenance6) {
    VkBuffer b2[2];
    VkBindBufferMemoryInfo bm[2];
    VkBindMemoryStatusKHR bs[2];
    VkResult rr[2] = {99, 99};
    for (int i = 0; i < 2; i++) {
      CK(vkCreateBuffer(
          dev, &(VkBufferCreateInfo){VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = 4096, .usage = 0x22}, 0,
          &b2[i]));
      VkMemoryRequirements mr;
      vkGetBufferMemoryRequirements(dev, b2[i], &mr);
      VkDeviceMemory m;
      CK(vkAllocateMemory(dev,
                          &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, mr.size,
                                                  mt(mr.memoryTypeBits, 0)},
                          0, &m));
      bs[i] = (VkBindMemoryStatusKHR){VK_STRUCTURE_TYPE_BIND_MEMORY_STATUS_KHR, 0, &rr[i]};
      bm[i] = (VkBindBufferMemoryInfo){VK_STRUCTURE_TYPE_BIND_BUFFER_MEMORY_INFO, &bs[i], b2[i], m, 0};
    }
    VkResult r0 = vkBindBufferMemory2(dev, 2, bm);
    sprintf(d, "result %d, status %d %d", r0, rr[0], rr[1]);
    res("bind-status", r0 || rr[0] || rr[1], d);
    VkPipelineShaderStageCreateInfo ss[2] = {stg(1, pt_vert, sizeof pt_vert),
                                             stg(16, pt_frag, sizeof pt_frag)};
    VkPipelineVertexInputStateCreateInfo vi = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                                 .topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST};
    VkViewport vp = {0, 0, 64, 64, 0, 1};
    VkRect2D sc = {{0, 0}, {64, 64}};
    VkPipelineViewportStateCreateInfo vs = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                            .viewportCount = 1, .pViewports = &vp, .scissorCount = 1,
                                            .pScissors = &sc};
    VkPipelineRasterizationStateCreateInfo rs = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                                 .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo ms = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                               .rasterizationSamples = 1};
    VkPipelineColorBlendAttachmentState ba2 = {.colorWriteMask = 15};
    VkPipelineColorBlendStateCreateInfo cs = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                              .attachmentCount = 1, .pAttachments = &ba2};
    VkGraphicsPipelineCreateInfo gp = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                                       .stageCount = 2,
                                       .pNext = prn,
                                       .pStages = ss,
                                       .pVertexInputState = &vi,
                                       .pInputAssemblyState = &ia,
                                       .pViewportState = &vs,
                                       .pRasterizationState = &rs,
                                       .pMultisampleState = &ms,
                                       .pColorBlendState = &cs,
                                       .layout = pl,
                                       .renderPass = rp};
    VkPipeline p;
    CK(vkCreateGraphicsPipelines(dev, 0, 1, &gp, 0, &p));
    memset(o.p, 0, 65536);
    begin();
    vkCmdBeginRenderPass(cb, &rb, 0);
    vkCmdBindPipeline(cb, 0, p);
    vkCmdBindIndexBuffer(cb, VK_NULL_HANDLE, 0, VK_INDEX_TYPE_UINT16);
    vkCmdDrawIndexed(cb, 5, 1, 100, 7, 0);
    vkCmdDrawIndexed(cb, 100000, 1, 0, 9, 0);
    vkCmdEndRenderPass(cb);
    end();
    bad = 0;
    for (int i = 0; i < 1000; i++) bad += o.p[i] != (i == 7 ? 5 : i == 9 ? 100000 : 0);
    sprintf(d,
            "draws without an index buffer: vertex 7 ran %u times (5), vertex 9 %u (100000), others wrong=%d",
            o.p[7], o.p[9], bad);
    res("null-index", bad, d);
  } else
    puts("SKIP maintenance6   feature is off");
  // 7: all the limits at the same time
  if (pp.limits.maxBoundDescriptorSets >= 7 && pp.limits.maxPushConstantsSize >= 256 &&
      pp.limits.maxComputeWorkGroupInvocations >= 256 && pp.limits.maxUniformBufferRange >= 65536) {
    VkDescriptorSetLayoutBinding b2[2] = {{0, 6, 2, VK_SHADER_STAGE_COMPUTE_BIT},
                                          {1, 7, 2, VK_SHADER_STAGE_COMPUTE_BIT}};
    VkDescriptorSetLayout l2, l7[7];
    CK(vkCreateDescriptorSetLayout(
        dev,
        &(VkDescriptorSetLayoutCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                           .bindingCount = 2, .pBindings = b2},
        0, &l2));
    for (int i = 0; i < 7; i++) l7[i] = l2;
    VkPushConstantRange r2 = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 256};
    VkPipelineLayout p7;
    CK(vkCreatePipelineLayout(dev,
                              &(VkPipelineLayoutCreateInfo){
                                  VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 7,
                                  .pSetLayouts = l7, .pushConstantRangeCount = 1, .pPushConstantRanges = &r2},
                              0, &p7));
    VkDescriptorPoolSize z2[] = {{6, 14}, {7, 14}};
    VkDescriptorPool d2;
    CK(vkCreateDescriptorPool(
        dev,
        &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 7,
                                      .poolSizeCount = 2, .pPoolSizes = z2},
        0, &d2));
    VkDescriptorSet s7[7];
    CK(vkAllocateDescriptorSets(
        dev,
        &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = d2,
                                       .descriptorSetCount = 7, .pSetLayouts = l7},
        s7));
    Buf u[7][2], x[7][2];
    for (int i = 0; i < 7; i++)
      for (int k = 0; k < 2; k++) {
        u[i][k] = buf(65536, 0, 0);
        x[i][k] = buf(65536, 0, 0);
        for (int j = 0; j < 16384; j++) {
          u[i][k].p[j] = j * 7 + i * 100 + k;
          x[i][k].p[j] = j * 5 + i * 1000 + k;
        }
        VkDescriptorBufferInfo n1 = {u[i][k].b, 0, 65536}, n2 = {x[i][k].b, 0, 65536};
        VkWriteDescriptorSet w2[2] = {{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, s7[i], 0, k, 1, 6, 0, &n1},
                                      {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, s7[i], 1, k, 1, 7, 0, &n2}};
        vkUpdateDescriptorSets(dev, 2, w2, 0, 0);
      }
    uint32_t pcv[64];
    for (int i = 0; i < 64; i++) pcv[i] = i * i + 3;
    VkPipelineLayout save = pl;
    pl = p7;
    VkPipeline p = COMP(lim_comp);
    pl = save;
    CK(vkBeginCommandBuffer(cb, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}));
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, p);
    vkCmdBindDescriptorSets(cb, 1, p7, 0, 7, s7, 0, 0);
    vkCmdPushConstants(cb, p7, VK_SHADER_STAGE_COMPUTE_BIT, 0, 256, pcv);
    vkCmdDispatch(cb, 40, 1, 1);
    end();
    uint32_t t0 = 0;
    bad = 0;
    for (uint32_t i = 0; i < 256; i++) t0 += (i * 3 + pcv[i % 64]) * (i + 1);
    for (uint32_t g = 0; g < 10240; g++) {
      uint32_t l = g % 256, e = t0 + (g & ~255u) + (l + 255) % 256;
      for (int i = 0; i < 7; i++) {
        e += (16383 * 7 + i * 100) + (l * 4 * 7 + i * 100 + 1) + (l * 5 + i * 1000);
        bad += x[i][1].p[g] != e;
      }
    }
    sprintf(
        d,
        "7 sets, 14 UBOs of 64 KiB, 14 SSBOs, 256 B push constants, 256 invocations with barriers: %d wrong",
        bad);
    res("limits", bad, d);
  } else
    puts("SKIP limits        smaller than 1.4");
  // 8: transfer queue
  if (nfam > 1) {
    VkQueue tq;
    vkGetDeviceQueue(dev, 1, 0, &tq);
    VkCommandPool c2;
    VkCommandBuffer t;
    CK(vkCreateCommandPool(
        dev, &(VkCommandPoolCreateInfo){VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = 1}, 0,
        &c2));
    CK(vkAllocateCommandBuffers(
        dev, &(VkCommandBufferAllocateInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, c2, 0, 1},
        &t));
    VkImageView iv;
    VkImage ti = img(VK_FORMAT_R32_UINT, 1, 1, 7, VK_IMAGE_VIEW_TYPE_2D, &iv);
    for (int i = 0; i < 16384; i++) {
      D.p[i] = i * 11 + 5;
      F.p[i] = 0;
    }
    CK(vkBeginCommandBuffer(t, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}));
    VkImageMemoryBarrier b0 = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                               0,
                               0,
                               VK_ACCESS_TRANSFER_WRITE_BIT,
                               0,
                               1,
                               -1u,
                               -1u,
                               ti,
                               {1, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(t, 1, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, 0, 0, 0, 1, &b0);
    VkBufferImageCopy c0 = {0, 0, 0, {1, 0, 0, 1}, {0}, {16, 16, 1}};
    vkCmdCopyBufferToImage(t, D.b, ti, 1, 1, &c0);
    VkMemoryBarrier mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, VK_ACCESS_TRANSFER_WRITE_BIT,
                          VK_ACCESS_TRANSFER_READ_BIT};
    vkCmdPipelineBarrier(t, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &mb, 0, 0,
                         0, 0);
    vkCmdCopyImageToBuffer(t, ti, 1, F.b, 1, &c0);
    VkBufferCopy bcp = {4096, 8192, 32768};
    vkCmdCopyBuffer(t, D.b, F.b, 1, &bcp);
    vkCmdFillBuffer(t, F.b, 49152, 4096, 0x1234);
    VkMemoryBarrier hb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, VK_ACCESS_TRANSFER_WRITE_BIT,
                          VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(t, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &hb, 0, 0, 0,
                         0);
    CK(vkEndCommandBuffer(t));
    CK(vkQueueSubmit(
        tq, 1, &(VkSubmitInfo){VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &t},
        fe));
    CK(vkWaitForFences(dev, 1, &fe, 1, 20000000000ull));
    vkResetFences(dev, 1, &fe);
    int e1 = 0, e2 = 0, e3 = 0;
    for (int i = 0; i < 256; i++) e1 += F.p[i] != (uint32_t)i * 11 + 5;
    for (int i = 0; i < 8192; i++) e2 += F.p[2048 + i] != (uint32_t)(1024 + i) * 11 + 5;
    for (int i = 0; i < 1024; i++) e3 += F.p[12288 + i] != 0x1234;
    sprintf(d, "family flags 0x%x: image round trip=%d buffer copy=%d fill=%d wrong", qf[1].queueFlags, e1,
            e2, e3);
    res("transfer-q", e1 + e2 + e3, d);
  } else
    puts("SKIP transfer-q    one queue family");
  // 9: 8 colour attachments, render pass and dynamic rendering, clear then load + blend
  for (int dyn = 0; dyn < 3; dyn++) {
    if (pp.limits.maxColorAttachments < 8) {
      puts("SKIP mrt8          fewer than 8 attachments");
      break;
    }
    if (dyn && !fd.dynamicRendering) break;
    static const VkFormat mf[8] = {
        VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_R16G16B16A16_SFLOAT,
        VK_FORMAT_R32_UINT,       VK_FORMAT_R8G8B8A8_UNORM,      VK_FORMAT_R32G32B32A32_SFLOAT,
        VK_FORMAT_R32_UINT,       VK_FORMAT_R16G16B16A16_SFLOAT};
    static const int mk[8] = {0, 1, 2, 3, 0, 1, 3, 2};
    VkImage mi[8];
    VkImageView mv[8];
    for (int i = 0; i < 8; i++) mi[i] = img(mf[i], 1, 1, 0x11, VK_IMAGE_VIEW_TYPE_2D, &mv[i]);
    VkImage mm[8];
    VkImageView mw[8];
    if (dyn == 2) {
      smp = 4;
      for (int i = 0; i < 8; i++) mm[i] = img(mf[i], 1, 1, 0x10, VK_IMAGE_VIEW_TYPE_2D, &mw[i]);
    }
    VkClearValue cl[8];
    for (int i = 0; i < 8; i++) {
      if (mk[i] == 3)
        cl[i].color.uint32[0] = 1000 + i;
      else
        for (int c = 0; c < 4; c++) cl[i].color.float32[c] = (i * 4 + c) / 255.0f;
    }
    VkRenderPass mr[2] = {0};
    VkFramebuffer mfb[2] = {0};
    VkPipelineRenderingCreateInfo pri2 = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
                                          .colorAttachmentCount = 8, .pColorAttachmentFormats = mf};
    VkPipelineShaderStageCreateInfo ss[2] = {stg(1, quad_vert, sizeof quad_vert),
                                             stg(16, mrt_frag, sizeof mrt_frag)};
    VkPipeline mp2[2];
    for (int pass = 0; pass < 2; pass++) {
      if (!dyn) {
        VkAttachmentDescription a8[8];
        VkAttachmentReference r8[8];
        for (int i = 0; i < 8; i++) {
          a8[i] = (VkAttachmentDescription){0,
                                            mf[i],
                                            1,
                                            pass ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
                                            VK_ATTACHMENT_STORE_OP_STORE,
                                            2,
                                            1,
                                            pass ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_UNDEFINED,
                                            VK_IMAGE_LAYOUT_GENERAL};
          r8[i] = (VkAttachmentReference){i, VK_IMAGE_LAYOUT_GENERAL};
        }
        VkSubpassDescription s8 = {.colorAttachmentCount = 8, .pColorAttachments = r8};
        CK(vkCreateRenderPass(
            dev,
            &(VkRenderPassCreateInfo){VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 8,
                                      .pAttachments = a8, .subpassCount = 1, .pSubpasses = &s8},
            0, &mr[pass]));
        CK(vkCreateFramebuffer(
            dev,
            &(VkFramebufferCreateInfo){VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = mr[pass],
                                       .attachmentCount = 8, .pAttachments = mv, .width = 64, .height = 64,
                                       .layers = 1},
            0, &mfb[pass]));
      }
      mp2[pass] = gfx(ss, 8, pass, 0xb7, dyn ? &pri2 : 0, pl, mr[pass]);
    }
    Buf rbk = buf(8 * 65536, 0, 0);
    begin();
    if (dyn) {
      VkImageMemoryBarrier b8[8];
      for (int i = 0; i < 8; i++)
        b8[i] = (VkImageMemoryBarrier){
            VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0, 0x180, 0, 1, -1u, -1u, mi[i], {1, 0, 1, 0, 1}};
      vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 8, b8);
      if (dyn == 2) {
        for (int i = 0; i < 8; i++) b8[i].image = mm[i];
        vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 8, b8);
      }
    }
    for (int pass = 0; pass < 2; pass++) {
      float pcq[8] = {-1, -1, pass ? 1 : 0, pass ? 0 : 1, pass ? 2 : 7, 0, 0, 0};
      if (dyn) {
        VkRenderingAttachmentInfo ra[8];
        for (int i = 0; i < 8; i++)
          ra[i] = (VkRenderingAttachmentInfo){
              VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
              .imageView = mv[i],
              .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
              .loadOp = pass ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
              .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
              .clearValue = cl[i]};
        if (dyn == 2)
          for (int i = 0; i < 8; i++) {
            ra[i].imageView = mw[i];
            if (pass) {
              ra[i].resolveMode = mk[i] == 3 ? VK_RESOLVE_MODE_SAMPLE_ZERO_BIT : VK_RESOLVE_MODE_AVERAGE_BIT;
              ra[i].resolveImageView = mv[i];
              ra[i].resolveImageLayout = VK_IMAGE_LAYOUT_GENERAL;
            }
          }
        vkCmdBeginRenderingKHR(
            cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {64, 64}},
                                   .layerCount = 1, .colorAttachmentCount = 8, .pColorAttachments = ra});
      } else
        vkCmdBeginRenderPass(
            cb,
            &(VkRenderPassBeginInfo){
                VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, 0, mr[pass], mfb[pass], {{0, 0}, {64, 64}}, 8, cl},
            0);
      vkCmdBindPipeline(cb, 0, mp2[pass]);
      vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_ALL, 0, 32, pcq);
      vkCmdDraw(cb, 6, 1, 0, 0);
      if (dyn)
        vkCmdEndRenderingKHR(cb);
      else
        vkCmdEndRenderPass(cb);
      bar();
    }
    for (int i = 0; i < 8; i++) {
      VkBufferImageCopy c8 = {i * 65536, 0, 0, {1, 0, 0, 1}, {0}, {64, 64, 1}};
      vkCmdCopyImageToBuffer(cb, mi[i], VK_IMAGE_LAYOUT_GENERAL, rbk.b, 1, &c8);
    }
    end();
    int e8[8] = {0};
    bad = 0;
    for (int i = 0; i < 8; i++)
      for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
          uint8_t* bp = (uint8_t*)rbk.p + i * 65536;
          int px = y * 64 + x, in0 = x < 32, in1 = y < 32, w = 0;
          if (mk[i] == 3) {
            uint32_t v = ((uint32_t*)bp)[px], e = in1   ? 2 * (i + 1) + x + y * 64
                                                  : in0 ? 7 * (i + 1) + x + y * 64
                                                        : 1000 + i;
            w = v != e;
          } else
            for (int c = 0; c < 4; c++) {
              float f0[4] = {i + 1 + x, y, i * 3, 7}, f1[4] = {i + 1 + x, y, i * 3, 2},
                    e = (in0 ? f0[c] : i * 4 + c) + (in1 ? f1[c] : 0),
                    v = mk[i] == 0   ? bp[px * 4 + c]
                        : mk[i] == 1 ? ((float*)bp)[px * 4 + c] * 255
                                     : half2f(((uint16_t*)bp)[px * 4 + c]) * 255;
              if (mk[i] == 0 && e > 255) e = 255;
              w |= fabsf(v - e) > (mk[i] == 0 ? 1.01f : 0.3f);
              if (w && getenv("V") && !e8[i])
                printf("  small mrt att %d x=%d y=%d c=%d got %g expected %g\n", i, x, y, c, v, e);
            }
          e8[i] += w;
          bad += w;
        }
    sprintf(d, "%s, clear + draw, load + blend: wrong pixels per attachment %d %d %d %d %d %d %d %d",
            dyn == 2 ? "dynamic, 4 samples"
            : dyn    ? "dynamic"
                     : "render pass",
            e8[0], e8[1], e8[2], e8[3], e8[4], e8[5], e8[6], e8[7]);
    res("mrt8", bad, d);
    smp = 1;
  }
  // 10: dynamic rendering local read with location and input maps
  if (fl.dynamicRenderingLocalRead)
    for (int sec = 0; sec < 2; sec++) {
      VkImage li[5];
      VkImageView lv[5];
      VkFormat lf[5];
      for (int i = 0; i < 5; i++) {
        lf[i] = VK_FORMAT_R32G32B32A32_SFLOAT;
        li[i] = img(lf[i], 1, 1, 0x91, VK_IMAGE_VIEW_TYPE_2D, &lv[i]);
      }
      VkDescriptorSetLayoutBinding lb4[4];
      for (int i = 0; i < 4; i++)
        lb4[i] = (VkDescriptorSetLayoutBinding){i, 10, 1, VK_SHADER_STAGE_FRAGMENT_BIT};
      VkDescriptorSetLayout ll;
      CK(vkCreateDescriptorSetLayout(
          dev,
          &(VkDescriptorSetLayoutCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                             .bindingCount = 4, .pBindings = lb4},
          0, &ll));
      VkPushConstantRange lr = {VK_SHADER_STAGE_ALL, 0, 32};
      VkPipelineLayout lp;
      CK(vkCreatePipelineLayout(
          dev,
          &(VkPipelineLayoutCreateInfo){VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1,
                                        .pSetLayouts = &ll, .pushConstantRangeCount = 1,
                                        .pPushConstantRanges = &lr},
          0, &lp));
      VkDescriptorPoolSize lz = {10, 4};
      VkDescriptorPool ld2;
      VkDescriptorSet ls;
      CK(vkCreateDescriptorPool(
          dev,
          &(VkDescriptorPoolCreateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1,
                                        .poolSizeCount = 1, .pPoolSizes = &lz},
          0, &ld2));
      CK(vkAllocateDescriptorSets(
          dev,
          &(VkDescriptorSetAllocateInfo){VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                         .descriptorPool = ld2, .descriptorSetCount = 1, .pSetLayouts = &ll},
          &ls));
      // attachment i of the first draw has location 3 - i; the second draw reads attachment i as input (i +
      // 1) % 4 and writes attachment 4 as location 0
      uint32_t U = VK_ATTACHMENT_UNUSED, locA[5] = {3, 2, 1, 0, U}, locB[5] = {U, U, U, U, 0},
               inB[5] = {1, 2, 3, 0, U};
      VkRenderingAttachmentLocationInfoKHR la = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_LOCATION_INFO_KHR, 0,
                                                 5, locA},
                                           lbi = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_LOCATION_INFO_KHR, 0,
                                                  5, locB};
      VkRenderingInputAttachmentIndexInfoKHR ii5 = {
          VK_STRUCTURE_TYPE_RENDERING_INPUT_ATTACHMENT_INDEX_INFO_KHR, &lbi, 5, inB};
      for (int i = 0; i < 4; i++) {
        VkDescriptorImageInfo di2 = {0, lv[i], VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ_KHR};
        vkUpdateDescriptorSets(
            dev, 1,
            &(VkWriteDescriptorSet){VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, ls, inB[i], 0, 1, 10, &di2}, 0,
            0);
      }
      VkPipelineRenderingCreateInfo pa = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, &la, 0, 5, lf},
                                    pb = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, &ii5, 0, 5, lf};
      VkPipelineShaderStageCreateInfo sa[2] = {stg(1, quad_vert, sizeof quad_vert),
                                               stg(16, lr_a_frag, sizeof lr_a_frag)},
                                      sb[2] = {stg(1, quad_vert, sizeof quad_vert),
                                               stg(16, lr_b_frag, sizeof lr_b_frag)};
      VkPipeline qa = gfx(sa, 5, 0, 0, &pa, lp, 0), qb = gfx(sb, 5, 0, 0, &pb, lp, 0);
      Buf rbk = buf(5 * 65536, 0, 0);
      CK(vkBeginCommandBuffer(cb, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}));
      VkImageMemoryBarrier b5[5];
      for (int i = 0; i < 5; i++)
        b5[i] = (VkImageMemoryBarrier){
            VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,   0,   0,   0x180, 0,
            VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ_KHR, -1u, -1u, li[i], {1, 0, 1, 0, 1}};
      vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 5, b5);
      VkRenderingAttachmentInfo ra[5];
      for (int i = 0; i < 5; i++)
        ra[i] = (VkRenderingAttachmentInfo){VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                                            .imageView = lv[i],
                                            .imageLayout = VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ_KHR,
                                            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                                            .clearValue.color.float32 = {-1, -1, -1, -1}};
      vkCmdBeginRenderingKHR(
          cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO,
                                 .flags = sec ? VK_RENDERING_CONTENTS_SECONDARY_COMMAND_BUFFERS_BIT : 0,
                                 .renderArea = {{0, 0}, {64, 64}}, .layerCount = 1, .colorAttachmentCount = 5,
                                 .pColorAttachments = ra});
      VkMemoryBarrier lm = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                            VK_ACCESS_INPUT_ATTACHMENT_READ_BIT},
                      lm2 = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, VK_ACCESS_INPUT_ATTACHMENT_READ_BIT,
                             VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
      VkCommandBuffer sc2[2];
      if (sec)
        CK(vkAllocateCommandBuffers(
            dev, &(VkCommandBufferAllocateInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, cp, 1, 2},
            sc2));
      for (int k2 = 0; k2 < 2; k2++) {
        VkCommandBuffer c = sec ? sc2[k2] : cb;
        VkCommandBufferInheritanceRenderingInfo ir = {
            VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_RENDERING_INFO, &la, .colorAttachmentCount = 5,
            .pColorAttachmentFormats = lf, .rasterizationSamples = 1};
        VkCommandBufferInheritanceInfo inh = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO, &ir};
        if (sec)
          CK(vkBeginCommandBuffer(
              c, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0,
                                             VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT, &inh}));
        vkCmdBindDescriptorSets(c, 0, lp, 0, 1, &ls, 0, 0);
        float p1[8] = {-1, -1, k2 ? 0 : 1, 1, k2 ? 5 : 2}, p2[8] = {-1, -1, k2 ? 0 : 1, 1, 0};
        vkCmdSetRenderingAttachmentLocationsKHR(c, &la);
        vkCmdBindPipeline(c, 0, qa);
        vkCmdPushConstants(c, lp, VK_SHADER_STAGE_ALL, 0, 32, p1);
        vkCmdDraw(c, 6, 1, 0, 0);
        vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_DEPENDENCY_BY_REGION_BIT, 1, &lm, 0, 0,
                             0, 0);
        vkCmdSetRenderingAttachmentLocationsKHR(c, &lbi);
        vkCmdSetRenderingInputAttachmentIndicesKHR(c, &ii5);
        vkCmdBindPipeline(c, 0, qb);
        vkCmdPushConstants(c, lp, VK_SHADER_STAGE_ALL, 0, 32, p2);
        vkCmdDraw(c, 6, 1, 0, 0);
        vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                             VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_DEPENDENCY_BY_REGION_BIT, 1,
                             &lm2, 0, 0, 0, 0);
        if (sec) CK(vkEndCommandBuffer(c));
      }
      if (sec) vkCmdExecuteCommands(cb, 2, sc2);
      vkCmdEndRenderingKHR(cb);
      bar();
      for (int i = 0; i < 5; i++) {
        VkBufferImageCopy c5 = {i * 65536, 0, 0, {1, 0, 0, 1}, {0}, {64, 64, 1}};
        VkImageMemoryBarrier t5 = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                                   0,
                                   0x100,
                                   0x800,
                                   VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ_KHR,
                                   1,
                                   -1u,
                                   -1u,
                                   li[i],
                                   {1, 0, 1, 0, 1}};
        vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 1, &t5);
        vkCmdCopyImageToBuffer(cb, li[i], VK_IMAGE_LAYOUT_GENERAL, rbk.b, 1, &c5);
      }
      end();
      int e5[5] = {0};
      bad = 0;
      for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
          float K = x < 32 ? 5 : 2, at[4][4], in4[4][4], e[4];
          for (int i = 0; i < 4; i++) {
            int loc = 3 - i;
            float v[4] = {loc + 1, x, y, (loc + 1) * K};
            memcpy(at[i], v, 16);
            memcpy(in4[inB[i]], v, 16);
            int w = memcmp((float*)rbk.p + i * 16384 + (y * 64 + x) * 4, v, 16) != 0;
            e5[i] += w;
            bad += w;
          }
          e[0] = in4[0][0] + in4[1][0] * 10 + in4[2][0] * 100 + in4[3][0] * 1000;
          e[1] = in4[0][1] + in4[1][2] * 64;
          e[2] = in4[2][1] + in4[3][2] * 64;
          e[3] = in4[0][3] + in4[1][3] * 2 + in4[2][3] * 3 + in4[3][3] * 4;
          float* g = (float*)rbk.p + 4 * 16384 + (y * 64 + x) * 4;
          int w = memcmp(g, e, 16) != 0;
          if (w && !e5[4] && getenv("V"))
            printf("  small lr x=%d y=%d got %g %g %g %g expected %g %g %g %g\n", x, y, g[0], g[1], g[2],
                   g[3], e[0], e[1], e[2], e[3]);
          e5[4] += w;
          bad += w;
        }
      sprintf(d,
              "%s, 5 attachments, remapped outputs and inputs, 2 rounds: wrong pixels %d %d %d %d, result %d",
              sec ? "secondary" : "primary", e5[0], e5[1], e5[2], e5[3], e5[4]);
      res("local-read", bad, d);
    }
  else
    puts("SKIP local-read    dynamicRenderingLocalRead is off");
  // 11: alpha to coverage uses the alpha of location 0, whatever attachment it is written to
  if (fl.dynamicRenderingLocalRead) {
    VkImage ai2[2];
    VkImageView av2[2];
    VkFormat af[2] = {VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_R32G32B32A32_SFLOAT};
    for (int i = 0; i < 2; i++) ai2[i] = img(af[i], 1, 1, 0x11, VK_IMAGE_VIEW_TYPE_2D, &av2[i]);
    uint32_t loc[2] = {1, 0};
    VkRenderingAttachmentLocationInfoKHR la = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_LOCATION_INFO_KHR, 0, 2,
                                               loc};
    VkPipelineRenderingCreateInfo pa = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, &la, 0, 2, af};
    VkPipelineShaderStageCreateInfo sa[2] = {stg(1, quad_vert, sizeof quad_vert),
                                             stg(16, a2c_frag, sizeof a2c_frag)};
    a2c = 1;
    VkPipeline ap = gfx(sa, 2, 0, 0, &pa, pl, 0);
    a2c = 0;
    Buf rbk = buf(2 * 65536, 0, 0);
    begin();
    VkRenderingAttachmentInfo ra[2];
    for (int i = 0; i < 2; i++) {
      VkImageMemoryBarrier b2 = {
          VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0, 0x180, 0, 1, -1u, -1u, ai2[i], {1, 0, 1, 0, 1}};
      vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 1, &b2);
      ra[i] = (VkRenderingAttachmentInfo){
          VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = av2[i],
          .imageLayout = VK_IMAGE_LAYOUT_GENERAL,      .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
          .storeOp = VK_ATTACHMENT_STORE_OP_STORE,     .clearValue.color.float32 = {-1, -1, -1, -1}};
    }
    vkCmdBeginRenderingKHR(
        cb, &(VkRenderingInfo){VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {64, 64}},
                               .layerCount = 1, .colorAttachmentCount = 2, .pColorAttachments = ra});
    vkCmdSetRenderingAttachmentLocationsKHR(cb, &la);
    vkCmdBindPipeline(cb, 0, ap);
    float pq[8] = {-1, -1, 1, 1};
    vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_ALL, 0, 32, pq);
    vkCmdDraw(cb, 6, 1, 0, 0);
    vkCmdEndRenderingKHR(cb);
    bar();
    for (int i = 0; i < 2; i++) {
      VkBufferImageCopy c2 = {i * 65536, 0, 0, {1, 0, 0, 1}, {0}, {64, 64, 1}};
      vkCmdCopyImageToBuffer(cb, ai2[i], VK_IMAGE_LAYOUT_GENERAL, rbk.b, 1, &c2);
    }
    end();
    bad = 0;
    for (int i = 0; i < 2; i++)
      for (int p = 0; p < 4096; p++) {
        float *g = (float*)rbk.p + (i * 4096 + p) * 4, dr = i ? 5 : 8;
        int w = g[0] != (p % 64 < 32 ? dr : -1);
        if (w && !bad && getenv("V"))
          printf("  small a2c att %d x=%d y=%d got %g\n", i, p % 64, p / 64, g[0]);
        bad += w;
      }
    sprintf(d, "alpha to coverage with swapped locations: %d wrong", bad);
    res("a2c-remap", bad, d);
  }
  // 14: sparse binding, and buffers without all of their memory
  if (!f2.features.sparseResidencyBuffer || !(qf[0].queueFlags & VK_QUEUE_SPARSE_BINDING_BIT))
    puts("SKIP sparse        sparse buffers are off");
  else {
    enum { SB = 65536, NB = 80 };
    VkBuffer sb;
    CK(vkCreateBuffer(
        dev,
        &(VkBufferCreateInfo){VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .flags = 3, .size = NB * SB - 100,
                              .usage = 0x1ff | (bda ? VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT : 0)},
        0, &sb));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(dev, sb, &mr);
    VkDeviceMemory A;
    uint32_t* ap;
    CK(vkAllocateMemory(
        dev,
        &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, 16 * SB, mt(mr.memoryTypeBits, 6)},
        0, &A));
    CK(vkMapMemory(dev, A, 0, VK_WHOLE_SIZE, 0, (void**)&ap));
    for (int i = 0; i < 4 * SB; i++) ap[i] = 0xa5a5a5a5;
    VkSemaphore se[2], tl;
    for (int i = 0; i < 2; i++)
      CK(vkCreateSemaphore(dev, &(VkSemaphoreCreateInfo){VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO}, 0,
                           &se[i]));
    CK(vkCreateSemaphore(
        dev,
        &(VkSemaphoreCreateInfo){VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
                                 &(VkSemaphoreTypeCreateInfo){VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO, 0,
                                                              VK_SEMAPHORE_TYPE_TIMELINE, 0}},
        0, &tl));
    int emem = 0, eshad = 0, erem = 0, eimg = 0, esync = 0, sz = mr.size != NB * SB || mr.alignment != SB;
    int at[16];
    for (int i = 0; i < 16; i++) at[i] = -1;
    // at[k] = block of the buffer that has block k of the memory. Blocks 31 to 33 cross the size of the
    // shared memory (2 MiB)
    VkSparseMemoryBind b1[3] = {
        {SB, SB, A, 0}, {31 * SB, 3 * SB, A, 3 * SB}, {(NB - 1) * SB, SB - 100, A, 9 * SB}};
    at[0] = 1;
    at[3] = 31;
    at[4] = 32;
    at[5] = 33;
    at[9] = NB - 1;
    VkSparseBufferMemoryBindInfo bb = {sb, 3, b1};
    CK(vkQueueBindSparse(
        q, 1,
        &(VkBindSparseInfo){VK_STRUCTURE_TYPE_BIND_SPARSE_INFO, .bufferBindCount = 1, .pBufferBinds = &bb},
        fe));
    CK(vkWaitForFences(dev, 1, &fe, 1, 5000000000ull));
    vkResetFences(dev, 1, &fe);
    begin();
    vkCmdFillBuffer(cb, sb, 0, VK_WHOLE_SIZE, 0x11110000);
    end();
    for (int k = 0; k < 16; k++)
      for (int w = 0; w < SB / 4 - 25; w++)
        emem += ap[k * SB / 4 + w] != (at[k] >= 0 ? 0x11110000 : 0xa5a5a5a5);
    if (bda) {
      pc.a = vkGetBufferDeviceAddress(
          dev, &(VkBufferDeviceAddressInfo){VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = sb});
      pc.n = (NB * SB - 256) / 256;
      pc.m = 0x77000000;
      for (int k = 0; k < 16; k++)
        if (at[k] >= 0)
          for (int i = 0; i < 256; i++) ap[k * SB / 4 + i * 64 + 1] = (at[k] * 256 + i) ^ pc.m;
      o.p[0] = 0;
      run(COMP(sparse_comp), pc.n / 64 + 1, 1);
      eshad += o.p[0] < 5 * 256 - 1;
      for (int k = 0; k < 16; k++)
        for (int i = 0; i < 255; i++)
          eshad += ap[k * SB / 4 + i * 64 + 2] != (at[k] >= 0 ? (at[k] * 256 + i) * 3 + pc.m : 0xa5a5a5a5);
    }
    // move block 1, remove block 32, both ordered by semaphores between two submissions
    VkCommandBuffer c2;
    CK(vkAllocateCommandBuffers(
        dev, &(VkCommandBufferAllocateInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, cp, 0, 1},
        &c2));
    CK(vkBeginCommandBuffer(cb, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}));
    vkCmdFillBuffer(cb, sb, 0, NB * SB - 100, 0x22220000);
    bar();
    CK(vkEndCommandBuffer(cb));
    CK(vkBeginCommandBuffer(c2, &(VkCommandBufferBeginInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}));
    vkCmdFillBuffer(c2, sb, 0, NB * SB - 100, 0x33330000);
    VkMemoryBarrier hb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, VK_ACCESS_MEMORY_WRITE_BIT,
                          VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(c2, 0x10000, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &hb, 0, 0, 0, 0);
    CK(vkEndCommandBuffer(c2));
    VkPipelineStageFlags all = 0x10000;
    CK(vkQueueSubmit(
        q, 1,
        &(VkSubmitInfo){VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb,
                        .signalSemaphoreCount = 1, .pSignalSemaphores = &se[0]},
        0));
    VkSparseMemoryBind b2[2] = {{SB, SB, A, 12 * SB}, {32 * SB, SB, 0, 0}};
    bb = (VkSparseBufferMemoryBindInfo){sb, 2, b2};
    CK(vkQueueBindSparse(
        q, 1,
        &(VkBindSparseInfo){VK_STRUCTURE_TYPE_BIND_SPARSE_INFO, .waitSemaphoreCount = 1,
                            .pWaitSemaphores = &se[0], .bufferBindCount = 1, .pBufferBinds = &bb,
                            .signalSemaphoreCount = 1, .pSignalSemaphores = &se[1]},
        0));
    CK(vkQueueSubmit(
        q, 1,
        &(VkSubmitInfo){VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = 1, .pWaitSemaphores = &se[1],
                        .pWaitDstStageMask = &all, .commandBufferCount = 1, .pCommandBuffers = &c2},
        fe));
    CK(vkWaitForFences(dev, 1, &fe, 1, 20000000000ull));
    vkResetFences(dev, 1, &fe);
    for (int k = 0; k < 16; k++) {
      uint32_t e = k == 0 || k == 4 ? 0x22220000 : k == 12 || at[k] >= 0 ? 0x33330000 : 0xa5a5a5a5;
      for (int w = 0; w < SB / 4 - 25; w++)
        if (e != 0xa5a5a5a5 || w % 64 != 2) erem += ap[k * SB / 4 + w] != e;
    }
    // a bind that waits for a value that is signaled later by the CPU must not block vkQueueBindSparse
    {
      uint64_t one = 1, two = 2, v = 0;
      VkTimelineSemaphoreSubmitInfo ts = {
          VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO, 0, 1, &one, 1, &two};
      VkSparseMemoryBind b3 = {40 * SB, SB, A, 14 * SB};
      bb = (VkSparseBufferMemoryBindInfo){sb, 1, &b3};
      CK(vkQueueBindSparse(q, 1,
                           &(VkBindSparseInfo){VK_STRUCTURE_TYPE_BIND_SPARSE_INFO, &ts, 1, &tl, 1, &bb,
                                               .signalSemaphoreCount = 1, .pSignalSemaphores = &tl},
                           fe));
      usleep(20000);
      esync += vkWaitForFences(dev, 1, &fe, 1, 0) != VK_TIMEOUT;
      CK(vkSignalSemaphore(dev, &(VkSemaphoreSignalInfo){VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO, 0, tl, 1}));
      CK(vkWaitForFences(dev, 1, &fe, 1, 5000000000ull));
      vkResetFences(dev, 1, &fe);
      vkGetSemaphoreCounterValue(dev, tl, &v);
      esync += v != 2;
      begin();
      vkCmdFillBuffer(cb, sb, 40 * SB, SB, 0x44440000);
      end();
      for (int w = 0; w < SB / 4; w++) esync += ap[14 * SB / 4 + w] != 0x44440000;
    }
    // an image whose memory is in blocks in the reverse order
    {
      VkImageCreateInfo ic = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                              .flags = VK_IMAGE_CREATE_SPARSE_BINDING_BIT,
                              .imageType = VK_IMAGE_TYPE_2D,
                              .format = VK_FORMAT_R32_UINT,
                              .extent = {256, 200, 1},
                              .mipLevels = 3,
                              .arrayLayers = 2,
                              .samples = 1,
                              .usage = 3};
      VkImage si;
      CK(vkCreateImage(dev, &ic, 0, &si));
      VkMemoryRequirements ir;
      vkGetImageMemoryRequirements(dev, si, &ir);
      int nb = ir.size / SB;
      eimg += ir.alignment != SB || ir.size % SB;
      VkDeviceMemory im2;
      CK(vkAllocateMemory(dev,
                          &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, ir.size,
                                                  mt(ir.memoryTypeBits, 0)},
                          0, &im2));
      VkSparseMemoryBind ib2[64];
      for (int i = 0; i < nb && i < 64; i++)
        ib2[i] = (VkSparseMemoryBind){i * SB, SB, im2, (nb - 1 - i) * SB};
      VkSparseImageOpaqueMemoryBindInfo io = {si, nb, ib2};
      CK(vkQueueBindSparse(q, 1,
                           &(VkBindSparseInfo){VK_STRUCTURE_TYPE_BIND_SPARSE_INFO, .imageOpaqueBindCount = 1,
                                               .pImageOpaqueBinds = &io},
                           fe));
      CK(vkWaitForFences(dev, 1, &fe, 1, 5000000000ull));
      vkResetFences(dev, 1, &fe);
      Buf up = buf(1 << 20, 0, 0), dn = buf(1 << 20, 0, 0);
      for (int i = 0; i < 1 << 18; i++) up.p[i] = i * 2654435761u;
      VkBufferImageCopy bc6[6];
      uint64_t off = 0;
      for (int i = 0; i < 6; i++) {
        uint32_t m = i % 3, w = 256 >> m, h2 = 200 >> m;
        bc6[i] = (VkBufferImageCopy){off, 0, 0, {1, m, i / 3, 1}, {0}, {w, h2, 1}};
        off += w * h2 * 4;
      }
      begin();
      VkImageMemoryBarrier ibr = {
          VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, 0, 0, 0x18000, 0, 1, -1u, -1u, si, {1, 0, 3, 0, 2}};
      vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 1, &ibr);
      vkCmdCopyBufferToImage(cb, up.b, si, 1, 6, bc6);
      bar();
      vkCmdCopyImageToBuffer(cb, si, 1, dn.b, 6, bc6);
      end();
      for (uint64_t i = 0; i < off / 4; i++) eimg += up.p[i] != dn.p[i];
    }
    // creation and destruction, with the memory freed first
    uint64_t t0 = raw();
    for (int i = 0; i < 100; i++) {
      VkBuffer x;
      CK(vkCreateBuffer(dev,
                        &(VkBufferCreateInfo){VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .flags = 3,
                                              .size = 70 * SB, .usage = 3},
                        0, &x));
      VkDeviceMemory m;
      CK(vkAllocateMemory(dev, &(VkMemoryAllocateInfo){VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, 2 * SB, 0},
                          0, &m));
      VkSparseMemoryBind b4 = {(i % 68) * SB, 2 * SB, m, 0};
      bb = (VkSparseBufferMemoryBindInfo){x, 1, &b4};
      CK(vkQueueBindSparse(
          q, 1,
          &(VkBindSparseInfo){VK_STRUCTURE_TYPE_BIND_SPARSE_INFO, .bufferBindCount = 1, .pBufferBinds = &bb},
          0));
      CK(vkQueueWaitIdle(q));
      vkFreeMemory(dev, m, 0);
      vkDestroyBuffer(dev, x, 0);
    }
    double tc = (raw() - t0) / 1e5;
    VkBuffer big;
    t0 = raw();
    VkResult rb1 = vkCreateBuffer(dev,
                                  &(VkBufferCreateInfo){VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .flags = 3,
                                                        .size = 1ull << 30, .usage = 3},
                                  0, &big);
    double tb1 = (raw() - t0) / 1e6;
    if (!rb1) vkDestroyBuffer(dev, big, 0);
    sprintf(d,
            "size %d, memory %d, shader %d, remap %d, semaphores %d, image %d wrong; create+bind+destroy "
            "%.0f us, 1 GiB in %.0f ms",
            sz, emem, eshad, erem, esync, eimg, tc, tb1);
    res("sparse", sz + emem + eshad + erem + esync + eimg + (rb1 != 0), d);
  }
  // 13: timestamps, in the clock CLOCK_MONOTONIC_RAW
  if (!qf[0].timestampValidBits)
    puts("SKIP timestamps    timestampValidBits is 0");
  else {
    VkPipeline sp = COMP(spin_comp);
    VkQueryPool tp;
    CK(vkCreateQueryPool(dev,
                         &(VkQueryPoolCreateInfo){VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
                                                  .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 40},
                         0, &tp));
    if (getenv("DRIFT")) {
      int secs = atoi(getenv("DRIFT"));
      uint64_t t0 = raw(), w0 = t0;
      int64_t lo = INT64_MAX, hi = INT64_MAX;
      for (int win = 0; raw() - t0 < secs * 1000000000ull;) {
        uint64_t t;
        vkResetQueryPool(dev, tp, 0, 1);
        begin();
        vkCmdWriteTimestamp(cb, 0x2000, tp, 0);
        uint64_t a = raw();
        end();
        uint64_t b = raw();
        CK(vkGetQueryPoolResults(dev, tp, 0, 1, 8, &t, 8, 3));
        if ((int64_t)(t - a) < lo) lo = t - a;
        if ((int64_t)(b - t) < hi) hi = b - t;
        if (b - w0 > secs * 100000000ull) {
          printf("PASS drift window %d: after submit %lld ns, before end %lld ns, suspended %ld ms\n", win++,
                 (long long)lo, (long long)hi, susp());
          w0 = b;
          lo = hi = INT64_MAX;
        }
      }
      return fails;
    }
    static const VkFormat tf[2] = {VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_R32G32B32A32_SFLOAT};
    VkImageView tv2[2], mv2;
    VkImage ti[2], mi2;
    for (int i = 0; i < 2; i++) ti[i] = img(tf[0], 1, 1, 0x13, VK_IMAGE_VIEW_TYPE_2D, &tv2[i]);
    mi2 = img(tf[0], 2, 1, 0x10, VK_IMAGE_VIEW_TYPE_2D_ARRAY, &mv2);
    VkPipelineRenderingCreateInfo pa = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
                                        .colorAttachmentCount = 2, .pColorAttachmentFormats = tf};
    VkPipelineShaderStageCreateInfo sa[2] = {stg(1, quad_vert, sizeof quad_vert),
                                             stg(16, a2c_frag, sizeof a2c_frag)};
    VkPipeline gp = gfx(sa, 2, 0, 0, &pa, pl, 0);
    float full[8] = {-1, -1, 1, 1};
    VkRenderingAttachmentInfo ra[2];
    for (int i = 0; i < 2; i++)
      ra[i] = (VkRenderingAttachmentInfo){VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = tv2[i],
                                          .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
                                          .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                          .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
    VkRenderingInfo ri = {VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {64, 64}}, .layerCount = 1,
                          .colorAttachmentCount = 2, .pColorAttachments = ra},
                    rs2 = ri, rm = ri;
    rs2.flags = VK_RENDERING_CONTENTS_SECONDARY_COMMAND_BUFFERS_BIT;
    VkRenderingAttachmentInfo rma = ra[0];
    rma.imageView = mv2;
    rm.colorAttachmentCount = 1;
    rm.pColorAttachments = &rma;
    rm.viewMask = 3;
    VkCommandBuffer s2;
    CK(vkAllocateCommandBuffers(
        dev, &(VkCommandBufferAllocateInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, cp, 1, 1},
        &s2));
    VkCommandBufferInheritanceRenderingInfo ir = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_RENDERING_INFO,
                                                  .colorAttachmentCount = 2, .pColorAttachmentFormats = tf,
                                                  .rasterizationSamples = 1};
    CK(vkBeginCommandBuffer(
        s2,
        &(VkCommandBufferBeginInfo){
            VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, 0, VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT,
            &(VkCommandBufferInheritanceInfo){VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO, &ir}}));
    vkCmdBindPipeline(s2, 0, gp);
    vkCmdPushConstants(s2, pl, VK_SHADER_STAGE_ALL, 0, 32, full);
    vkCmdDraw(s2, 6, 1, 0, 0);
    vkCmdWriteTimestamp(s2, 0x2000, tp, 6);
    CK(vkEndCommandBuffer(s2));
    Buf qb = buf(4096, 0, 0);
    int border = 0, bcpu = 0, bcopy = 0, bavail = 0, rounds = 6, bspin = 0;
    int64_t slo = INT64_MAX, shi = INT64_MAX;
    uint64_t last = 0;
    long s0 = susp();
    double spg = 0, spc = 0;
    pc.m = 100000;
    run(sp, 1, 1);
    {
      uint64_t a = raw();
      run(sp, 1, 1);
      spc = (raw() - a) / 1e3;
    }
    for (int rd = 0; rd < rounds; rd++) {
      usleep(rd % 2 ? 400000 : 0);
      for (int i = 0; i < 1024; i++) qb.p[i] = 0x55555555;
      if (rd & 1) vkResetQueryPool(dev, tp, 0, 40);
      begin();
      if (!(rd & 1)) vkCmdResetQueryPool(cb, tp, 0, 40);
      VkImageMemoryBarrier tb3[3];
      for (int i = 0; i < 3; i++)
        tb3[i] = (VkImageMemoryBarrier){VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                                        0,
                                        0,
                                        0x18000,
                                        0,
                                        1,
                                        -1u,
                                        -1u,
                                        i < 2 ? ti[i] : mi2,
                                        {1, 0, 1, 0, i < 2 ? 1 : 2}};
      vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 3, tb3);
      vkCmdWriteTimestamp(cb, 1, tp, 0);
      vkCmdWriteTimestamp(cb, 0x2000, tp, 1);
      disp(sp, 1, 1);
      vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, tp, 2);
      vkCmdBeginRenderingKHR(cb, &ri);
      vkCmdWriteTimestamp(cb, 1, tp, 3);
      vkCmdBindPipeline(cb, 0, gp);
      vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_ALL, 0, 32, full);
      vkCmdDraw(cb, 6, 1, 0, 0);
      vkCmdWriteTimestamp(cb, 0x2000, tp, 4);
      vkCmdEndRenderingKHR(cb);
      bar();
      vkCmdWriteTimestamp(cb, 0x2000, tp, 5);
      vkCmdBeginRenderingKHR(cb, &rs2);
      vkCmdExecuteCommands(cb, 1, &s2);
      vkCmdEndRenderingKHR(cb);
      bar();
      vkCmdBeginRenderingKHR(cb, &rm);
      vkCmdWriteTimestamp(cb, 0x2000, tp, 7);
      vkCmdEndRenderingKHR(cb);
      bar();
      VkImageCopy ic = {{1, 0, 0, 1}, {0}, {1, 0, 0, 1}, {0}, {64, 64, 1}};
      vkCmdCopyImage(cb, ti[0], 1, ti[1], 1, 1, &ic);
      vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, tp, 9);
      bar();
      vkCmdCopyQueryPoolResults(cb, tp, 0, 11, qb.b, 0, 16, 1 | 4);
      vkCmdCopyQueryPoolResults(cb, tp, 0, 10, qb.b, 1024, 4, 2);
      uint64_t c0 = raw();
      end();
      uint64_t c1 = raw(), t[11][2] = {0}, *g = (uint64_t*)qb.p;
      if (vkGetQueryPoolResults(dev, tp, 0, 10, sizeof t, t, 16, 1 | 2 | 4)) {
        bavail += 100;
        break;
      }
      if (vkGetQueryPoolResults(dev, tp, 10, 1, 16, t[10], 16, 1 | 4) != VK_NOT_READY || t[10][1]) bavail++;
      for (int i = 0; i < 10; i++) {
        border += i && t[i][0] < t[i - 1][0];
        bavail += !t[i][1];
        bcopy += g[i * 2] != t[i][0] || !g[i * 2 + 1] || qb.p[256 + i] != (uint32_t)t[i][0];
      }
      bcopy += g[20] != 0x5555555555555555ull || g[21];
      border += t[0][0] <= last;
      last = t[9][0];
      if ((int64_t)(t[0][0] - c0) < slo) slo = t[0][0] - c0;
      if ((int64_t)(c1 - t[9][0]) < shi) shi = c1 - t[9][0];
      bcpu += t[0][0] < c0 || t[9][0] > c1;
      spg = (t[2][0] - t[1][0]) / 1e3;
      bspin += spg < spc * 0.5 || spg > spc * 1.5;
      if (getenv("V")) {
        printf("  small ts round %d since submit (us):", rd);
        for (int i = 0; i < 10; i++) printf(" %.1f", (int64_t)(t[i][0] - c0) / 1e3);
        printf(" end %.1f\n", (c1 - c0) / 1e3);
      }
    }
    sprintf(d,
            "%d rounds, GPU off for %ld ms between them: out of order %d, outside of the CPU time %d "
            "(closest %.1f and %.1f us), copies %d, availability %d, long shader %.0f us (CPU %.0f)",
            rounds, susp() - s0, border, bcpu, slo / 1e3, shi / 1e3, bcopy, bavail, spg, spc);
    res("timestamps", border + bcpu + bcopy + bavail + bspin, d);
  }
  // 12: what Vulkan 1.4 makes mandatory without conditions (vk.xml) and the limits of the specification
  if (pp.apiVersion >= VK_API_VERSION_1_4) {
    VkPhysicalDeviceVulkan14Features v14 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES};
    VkPhysicalDeviceVulkan13Features v13 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &v14};
    VkPhysicalDeviceVulkan12Features v12 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &v13};
    VkPhysicalDeviceVulkan11Features v11 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &v12};
    VkPhysicalDeviceFeatures2 q2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &v11};
    vkGetPhysicalDeviceFeatures2(pd, &q2);
    int n = 0, k = 0;
    bad = 0;
    char* e = d;
#define R(f)                                                     \
  n++;                                                           \
  if (!(f)) {                                                    \
    bad++;                                                       \
    k += snprintf(d + k, sizeof d - k > 60 ? 60 : 0, " %s", #f); \
  }
    d[0] = 0;
    R(q2.features.depthBiasClamp)
    R(q2.features.depthClamp) R(q2.features.drawIndirectFirstInstance) R(
        q2.features.fragmentStoresAndAtomics) R(q2.features.fullDrawIndexUint32) R(q2.features.imageCubeArray)
        R(q2.features.independentBlend) R(q2.features.largePoints) R(q2.features.robustBufferAccess) R(
            q2.features.sampleRateShading) R(q2.features.samplerAnisotropy) R(q2.features
                                                                                  .shaderImageGatherExtended)
            R(q2.features.shaderInt16) R(q2.features.shaderSampledImageArrayDynamicIndexing) R(
                q2.features
                    .shaderStorageBufferArrayDynamicIndexing) R(q2.features
                                                                    .shaderStorageImageArrayDynamicIndexing)
                R(q2.features.shaderStorageImageExtendedFormats) R(
                    q2.features.shaderUniformBufferArrayDynamicIndexing) R(v11.multiview)
                    R(v11.samplerYcbcrConversion) R(v11.storageBuffer16BitAccess) R(v11.variablePointers) R(
                        v11.variablePointersStorageBuffer) R(v12.bufferDeviceAddress) R(v12.hostQueryReset)
                        R(v12.imagelessFramebuffer) R(v12.samplerMirrorClampToEdge) R(
                            v12.scalarBlockLayout) R(v12.separateDepthStencilLayouts) R(v12.shaderInt8)
                            R(v12.shaderStorageTexelBufferArrayDynamicIndexing) R(
                                v12.shaderSubgroupExtendedTypes)
                                R(v12.shaderUniformTexelBufferArrayDynamicIndexing) R(
                                    v12.storageBuffer8BitAccess) R(v12.subgroupBroadcastDynamicId)
                                    R(v12.timelineSemaphore) R(v12.uniformBufferStandardLayout) R(
                                        v12.vulkanMemoryModel) R(v12.vulkanMemoryModelDeviceScope)
                                        R(v13.computeFullSubgroups) R(v13.dynamicRendering) R(
                                            v13.inlineUniformBlock) R(v13.maintenance4)
                                            R(v13.pipelineCreationCacheControl) R(v13.privateData) R(
                                                v13.robustImageAccess) R(v13.shaderDemoteToHelperInvocation)
                                                R(v13.shaderIntegerDotProduct) R(v13.shaderTerminateInvocation) R(
                                                    v13.shaderZeroInitializeWorkgroupMemory)
                                                    R(v13.subgroupSizeControl) R(v13.synchronization2) R(
                                                        v14.bresenhamLines) R(v14.dynamicRenderingLocalRead)
                                                        R(v14.globalPriorityQuery) R(v14.indexTypeUint8) R(
                                                            v14.maintenance5) R(v14.maintenance6)
                                                            R(v14.pipelineRobustness) R(v14.pushDescriptor)
                                                                R(v14.shaderExpectAssume) R(
                                                                    v14.shaderFloatControls2)
                                                                    R(v14.shaderSubgroupRotate) R(
                                                                        v14.shaderSubgroupRotateClustered)
                                                                        R(v14.vertexAttributeInstanceRateDivisor) if (
                                                                            bad)
                                                                            printf("missing features:%s\n",
                                                                                   d);
    sprintf(e, "%d mandatory features of Vulkan 1.4, %d missing", n, bad);
    res("req-features", bad, d);
    const VkPhysicalDeviceLimits* L = &pp.limits;
    n = k = bad = 0;
    d[0] = 0;
    R(L->maxPushConstantsSize >= 256)
    R(L->maxBoundDescriptorSets >= 7) R(L->maxUniformBufferRange >= 65536)
        R(L->maxPerStageDescriptorUniformBuffers >= 15) R(L->maxComputeWorkGroupInvocations >= 256)
            R(L->maxComputeWorkGroupSize[0] >= 256) R(L->maxComputeWorkGroupSize[1] >= 256)
                R(L->maxComputeWorkGroupSize[2] >= 64) R(L->maxColorAttachments >= 8)
                    R(L->maxFragmentOutputAttachments >= 8) R(L->maxFragmentCombinedOutputResources >= 16)
                        R(L->timestampComputeAndGraphics) R(v14.hostImageCopy || nfam > 1) if (bad)
                            printf("missing limits:%s\n", d);
    sprintf(d, "%d limits of Vulkan 1.4, %d missing", n, bad);
    res("req-limits", bad, d);
  } else
    puts("SKIP req-features   the driver does not report Vulkan 1.4");
#undef R
  // 6: creation control and feedback
  if (fc.pipelineCreationCacheControl && fbk) {
    bad = 0;
    VkComputePipelineCreateInfo c0 = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                                      .stage = stg(VK_SHADER_STAGE_COMPUTE_BIT, img_read_comp,
                                                   sizeof img_read_comp),
                                      .layout = pl},
                                c3[3];
    for (int m = 0; m < 3; m++) {
      VkPipelineCreationFeedback fb3[3] = {0};
      VkPipelineCreationFeedbackCreateInfo fci[3];
      VkPipeline p3[3] = {0};
      for (int k = 0; k < 3; k++) {
        fci[k] = (VkPipelineCreationFeedbackCreateInfo){
            VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO, 0, &fb3[k]};
        c3[k] = c0;
        c3[k].pNext = &fci[k];
      }
      // a constant that the shader doesn't have, so that no cache knows the second pipeline
      uint32_t unique[2] = {(uint32_t)raw(), m};
      VkSpecializationMapEntry se[2] = {{100, 0, 4}, {101, 4, 4}};
      VkSpecializationInfo si = {2, se, sizeof unique, unique};
      c3[1].stage.pSpecializationInfo = &si;
      if (m)
        c3[1].flags = VK_PIPELINE_CREATE_FAIL_ON_PIPELINE_COMPILE_REQUIRED_BIT |
                      (m == 2 ? VK_PIPELINE_CREATE_EARLY_RETURN_ON_FAILURE_BIT : 0);
      VkResult r = vkCreateComputePipelines(dev, 0, 3, c3, 0, p3);
      bad += r != (m ? VK_PIPELINE_COMPILE_REQUIRED : 0) || !p3[0] || !p3[1] != !!m || !p3[2] != (m == 2) ||
             !fb3[0].flags || !fb3[0].duration;
    }
    res("creation", bad, "3 modes of compile-required and early return, feedback");
  } else
    puts("SKIP creation      features are off");
  printf("END fails=%d\n", fails);
  return !!fails;
}
