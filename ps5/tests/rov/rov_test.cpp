// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
// Crux2 - tfx.glsl's ordered view shaders, the lock first (0) against the source colour first (1).
//
//   rov_test <shader folder> render <case>...   draws overlapping triangles with both, compares every pixel
//   rov_test <shader folder> asm <case>...      writes the driver's code of both beside the shaders (.s)
//
// (run-rov-tests.sh makes the shaders. "asm" is for RADV without a GPU: RADV_FORCE_FAMILY=gfx1013.)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>
#define CK(x)                                                                                                          \
	do {                                                                                                               \
		VkResult r_ = (x);                                                                                             \
		if (r_) {                                                                                                      \
			printf("FAIL %s %d\n", #x, r_);                                                                            \
			exit(1);                                                                                                   \
		}                                                                                                              \
	} while (0)
static VkDevice d;
static VkPhysicalDevice pd;
static VkPhysicalDeviceMemoryProperties mp;
static VkQueue q;
static std::vector<char> rd(std::string p) {
	std::ifstream f(p, std::ios::binary);
	return {std::istreambuf_iterator<char>(f), {}};
}
static uint32_t mt(uint32_t bits, uint32_t f) {
	for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
		if ((bits >> i & 1) && (mp.memoryTypes[i].propertyFlags & f) == f)
			return i;
	exit(3);
}
struct Buf {
	VkBuffer b;
	void *p;
};
static Buf buf(size_t n) {
	Buf r;
	VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
	c.size = n;
	c.usage = 0x3 | 0x10;
	CK(vkCreateBuffer(d, &c, 0, &r.b));
	VkMemoryRequirements m;
	vkGetBufferMemoryRequirements(d, r.b, &m);
	VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, m.size, mt(m.memoryTypeBits, 6)};
	VkDeviceMemory mm;
	CK(vkAllocateMemory(d, &a, 0, &mm));
	vkBindBufferMemory(d, r.b, mm, 0);
	vkMapMemory(d, mm, 0, n, 0, &r.p);
	return r;
}
struct Img {
	VkImage i;
	VkImageView v;
	uint32_t w, h;
};
static Img img(VkFormat f, uint32_t w, uint32_t h, VkImageUsageFlags u) {
	Img r;
	r.w = w;
	r.h = h;
	VkImageCreateInfo c{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
	c.imageType = VK_IMAGE_TYPE_2D;
	c.format = f;
	c.extent = {w, h, 1};
	c.mipLevels = c.arrayLayers = 1;
	c.samples = VK_SAMPLE_COUNT_1_BIT;
	c.usage = u | 3;
	CK(vkCreateImage(d, &c, 0, &r.i));
	VkMemoryRequirements m;
	vkGetImageMemoryRequirements(d, r.i, &m);
	VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, 0, m.size, mt(m.memoryTypeBits, 1)};
	VkDeviceMemory mm;
	CK(vkAllocateMemory(d, &a, 0, &mm));
	vkBindImageMemory(d, r.i, mm, 0);
	VkImageViewCreateInfo v{
		VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, 0, 0, r.i, VK_IMAGE_VIEW_TYPE_2D, f, {}, {1, 0, 1, 0, 1}};
	CK(vkCreateImageView(d, &v, 0, &r.v));
	return r;
}
int main(int c, char **v) { // dir render|asm names...
	std::string dir = v[1];
	bool as = !strcmp(v[2], "asm");
	VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO};
	ai.apiVersion = VK_API_VERSION_1_3;
	VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
	ic.pApplicationInfo = &ai;
	VkInstance in;
	CK(vkCreateInstance(&ic, 0, &in));
	uint32_t n = 1;
	vkEnumeratePhysicalDevices(in, &n, &pd);
	if (!n)
		return puts("no device"), 1;
	VkPhysicalDeviceProperties pr;
	vkGetPhysicalDeviceProperties(pd, &pr);
	fprintf(stderr, "%s\n", pr.deviceName);
	vkGetPhysicalDeviceMemoryProperties(pd, &mp);
	float one = 1;
	VkDeviceQueueCreateInfo qc{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, 0, 0, 0, 1, &one};
	VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR pe{
		VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR, 0, 1};
	VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT il{
		VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT, as ? &pe : 0, 0, 1, 0};
	VkPhysicalDeviceVulkan13Features v13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &il};
	v13.dynamicRendering = 1;
	v13.shaderDemoteToHelperInvocation = 1;
	VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &v13};
	f2.features.fragmentStoresAndAtomics = 1;
	const char *ex[] = {"VK_EXT_fragment_shader_interlock", "VK_KHR_pipeline_executable_properties"};
	VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f2, 0, 1, &qc, 0, 0, as ? 2u : 1u, ex};
	CK(vkCreateDevice(pd, &dc, 0, &d));
	vkGetDeviceQueue(d, 0, 0, &q);
	VkSamplerCreateInfo sc{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
	sc.magFilter = sc.minFilter = VK_FILTER_LINEAR;
	VkSampler sm;
	vkCreateSampler(d, &sc, 0, &sm);
	VkDescriptorSetLayoutBinding b0{1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, 16};
	VkDescriptorSetLayoutBinding b1[5] = {{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, 16},
										  {1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, 16},
										  {2, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, 16},
										  {3, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, 16},
										  {4, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, 16}};
	VkDescriptorSetLayout sl[2];
	VkDescriptorSetLayoutCreateInfo lc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, 0, 0, 1, &b0};
	vkCreateDescriptorSetLayout(d, &lc, 0, &sl[0]);
	lc.bindingCount = 5;
	lc.pBindings = b1;
	vkCreateDescriptorSetLayout(d, &lc, 0, &sl[1]);
	VkPushConstantRange pcr{1, 0, 4};
	VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, 0, 0, 2, sl, 1, &pcr};
	VkPipelineLayout lay;
	vkCreatePipelineLayout(d, &pl, 0, &lay);
	auto mod = [&](std::string p) {
		auto s = rd(p);
		VkShaderModuleCreateInfo m{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, 0, 0, s.size(), (uint32_t *)s.data()};
		VkShaderModule o;
		CK(vkCreateShaderModule(d, &m, 0, &o));
		return o;
	};
	VkShaderModule vs = mod(dir + "/triangles.vert.spv");
	auto pipe = [&](std::string fr) {
		VkPipelineShaderStageCreateInfo st[2] = {
			{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0, VK_SHADER_STAGE_VERTEX_BIT, vs, "main"},
			{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, 0, 0, VK_SHADER_STAGE_FRAGMENT_BIT, mod(fr), "main"}};
		VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
		VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, 0, 0,
												  VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
		VkViewport vp{0, 0, 512, 512, 0, 1};
		VkRect2D r{{0, 0}, {512, 512}};
		VkPipelineViewportStateCreateInfo vw{
			VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, 0, 0, 1, &vp, 1, &r};
		VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
		rs.lineWidth = 1;
		VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, 0, 0,
												VK_SAMPLE_COUNT_1_BIT};
		VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
		VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
		VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
		VkGraphicsPipelineCreateInfo g{
			VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
			&ri,
			as ? (VkPipelineCreateFlags)(VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR |
										 VK_PIPELINE_CREATE_CAPTURE_INTERNAL_REPRESENTATIONS_BIT_KHR)
			   : 0u,
			2,
			st,
			&vi,
			&ia,
			0,
			&vw,
			&rs,
			&ms,
			&ds,
			&cb,
			0,
			lay};
		VkPipeline p;
		CK(vkCreateGraphicsPipelines(d, 0, 1, &g, 0, &p));
		return p;
	};
	if (as) {
		auto gs = (PFN_vkGetPipelineExecutableInternalRepresentationsKHR)vkGetDeviceProcAddr(
			d, "vkGetPipelineExecutableInternalRepresentationsKHR");
		auto gp =
			(PFN_vkGetPipelineExecutablePropertiesKHR)vkGetDeviceProcAddr(d, "vkGetPipelineExecutablePropertiesKHR");
		for (int i = 3; i < c; i++)
			for (int l = 0; l < 2; l++) {
				std::string f = dir + "/" + v[i] + "." + char('0' + l) + ".frag";
				VkPipeline p = pipe(f + ".spv");
				VkPipelineInfoKHR pi{VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR, 0, p};
				uint32_t m = 0;
				gp(d, &pi, &m, 0);
				std::vector<VkPipelineExecutablePropertiesKHR> pp(
					m, {VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_PROPERTIES_KHR});
				gp(d, &pi, &m, pp.data());
				for (uint32_t e = 0; e < m; e++)
					if (pp[e].stages & 16) {
						VkPipelineExecutableInfoKHR ei{VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INFO_KHR, 0, p, e};
						uint32_t k = 0;
						gs(d, &ei, &k, 0);
						std::vector<VkPipelineExecutableInternalRepresentationKHR> rr(
							k, {VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INTERNAL_REPRESENTATION_KHR});
						gs(d, &ei, &k, rr.data());
						std::vector<std::vector<char>> dd(k);
						for (uint32_t z = 0; z < k; z++) {
							dd[z].resize(rr[z].dataSize + 1);
							rr[z].pData = dd[z].data();
						}
						gs(d, &ei, &k, rr.data());
						for (uint32_t z = 0; z < k; z++)
							if (strstr(rr[z].name, "ssembly")) {
								std::ofstream(f + ".s") << dd[z].data();
							}
					}
			}
		return 0;
	}
	const uint32_t W = 512;
	Img tex = img(VK_FORMAT_R8G8B8A8_UNORM, 256, 256, 4), pal = img(VK_FORMAT_R8G8B8A8_UNORM, 256, 1, 4),
		prim = img(VK_FORMAT_R32_SFLOAT, W, W, 4), rt = img(VK_FORMAT_R8G8B8A8_UNORM, W, W, 8),
		dep = img(VK_FORMAT_R32_SFLOAT, W, W, 8);
	Buf ub = buf(4096), up = buf(W * W * 4), dn = buf(W * W * 8);
	memset(ub.p, 0, 4096);
	float *u = (float *)ub.p;
	u[0] = 40;
	u[1] = 90;
	u[2] = 160;
	u[3] = 100;
	u[4] = u[5] = u[6] = u[7] = 256;
	u[8] = 0.5f;
	u[9] = 1;
	u[10] = 0.9f;
	u[11] = 0.7f;
	((uint32_t *)u)[12] = 0x0f;
	((uint32_t *)u)[13] = 0xf0;
	((uint32_t *)u)[14] = 0x3c;
	((uint32_t *)u)[15] = 0x80;
	u[16] = u[17] = 0;
	u[18] = u[19] = 0;
	u[20] = u[21] = 0.05f;
	u[22] = u[23] = 0.93f;
	u[24] = 0;
	u[25] = 1;
	u[27] = 4;
	u[28] = u[29] = 0;
	u[30] = u[31] = 1;
	u[38] = u[39] = 0;
	u[40] = u[41] = 1.0f;
	for (int i = 0; i < 16; i++)
		u[44 + i] = (i * 7 % 8) - 4;
	u[60] = 6;
	u[61] = 1 / 6.f;
	u[64] = 1;
	VkDescriptorPoolSize ps[4] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1},
								  {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1},
								  {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 2},
								  {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 2}};
	VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, 0, 0, 2, 4, ps};
	VkDescriptorPool dpo;
	vkCreateDescriptorPool(d, &dp, 0, &dpo);
	VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, 0, dpo, 2, sl};
	VkDescriptorSet se[2];
	CK(vkAllocateDescriptorSets(d, &da, se));
	VkDescriptorBufferInfo bi{ub.b, 0, 4096};
	VkDescriptorImageInfo ii[5];
	Img *im[5] = {&tex, &pal, &rt, &dep, &prim};
	VkWriteDescriptorSet w[6];
	w[5] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, se[0], 1, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 0, &bi};
	for (uint32_t i = 0; i < 5; i++) {
		ii[i] = {sm, im[i]->v, VK_IMAGE_LAYOUT_GENERAL};
		w[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, 0, se[1], i, 0, 1, b1[i].descriptorType, &ii[i]};
	}
	vkUpdateDescriptorSets(d, 6, w, 0, 0);
	VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, 0, 2};
	VkCommandPool cpo;
	vkCreateCommandPool(d, &cp, 0, &cpo);
	VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, 0, cpo,
								   VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
	VkCommandBuffer cb;
	vkAllocateCommandBuffers(d, &ca, &cb);
	for (uint32_t i = 0, s = 1; i < W * W; i++) {
		s = s * 1664525 + 1013904223;
		((uint32_t *)up.p)[i] = s ^ (s >> 13);
	}
	bool bad = false;
	std::vector<std::vector<char>> prev;
	for (int i = 3; i < c; i++) {
		std::vector<char> res[2];
		for (int l = 0; l < 2; l++) {
			VkPipeline p = pipe(dir + "/" + v[i] + "." + char('0' + l) + ".frag.spv");
			for (uint32_t seed = 1; seed <= 4; seed++) {
				VkCommandBufferBeginInfo bb{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
				vkBeginCommandBuffer(cb, &bb);
				auto bar = [&]() {
					VkMemoryBarrier m{VK_STRUCTURE_TYPE_MEMORY_BARRIER, 0, 0x18000, 0x18000};
					vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 1, &m, 0, 0, 0, 0);
				};
				for (auto *x : im) {
					VkImageMemoryBarrier m{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
										   0,
										   0,
										   0x18000,
										   VK_IMAGE_LAYOUT_UNDEFINED,
										   VK_IMAGE_LAYOUT_GENERAL,
										   ~0u,
										   ~0u,
										   x->i,
										   {1, 0, 1, 0, 1}};
					vkCmdPipelineBarrier(cb, 0x10000, 0x10000, 0, 0, 0, 0, 0, 1, &m);
				}
				for (auto *x : {&tex, &pal, &rt}) {
					VkBufferImageCopy r{
						x == &rt ? 0u : x == &pal ? 64u : 128u, 0, 0, {1, 0, 0, 1}, {}, {x->w, x->h, 1}};
					vkCmdCopyBufferToImage(cb, up.b, x->i, VK_IMAGE_LAYOUT_GENERAL, 1, &r);
				}
				VkClearColorValue cc{{0.1f, 0, 0, 0}};
				VkImageSubresourceRange sr{1, 0, 1, 0, 1};
				vkCmdClearColorImage(cb, dep.i, VK_IMAGE_LAYOUT_GENERAL, &cc, 1, &sr);
				vkCmdClearColorImage(cb, prim.i, VK_IMAGE_LAYOUT_GENERAL, &cc, 1, &sr);
				bar();
				VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
				ri.renderArea = {{0, 0}, {W, W}};
				ri.layerCount = 1;
				vkCmdBeginRendering(cb, &ri);
				vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
				vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, lay, 0, 2, se, 0, 0);
				vkCmdPushConstants(cb, lay, 1, 0, 4, &seed);
				for (int k = 0; k < 6; k++)
					vkCmdDraw(cb, 90, 1, k * 90, 0);
				vkCmdEndRendering(cb);
				bar();
				VkBufferImageCopy r{0, 0, 0, {1, 0, 0, 1}, {}, {W, W, 1}};
				vkCmdCopyImageToBuffer(cb, rt.i, VK_IMAGE_LAYOUT_GENERAL, dn.b, 1, &r);
				r.bufferOffset = W * W * 4;
				vkCmdCopyImageToBuffer(cb, dep.i, VK_IMAGE_LAYOUT_GENERAL, dn.b, 1, &r);
				vkEndCommandBuffer(cb);
				VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO, 0, 0, 0, 0, 1, &cb};
				CK(vkQueueSubmit(q, 1, &s, 0));
				vkQueueWaitIdle(q);
				res[l].insert(res[l].end(), (char *)dn.p, (char *)dn.p + W * W * 8);
			}
		}
		size_t diff = 0, ch = 0;
		for (size_t z = 0; z < res[0].size(); z += 4) {
			diff += memcmp(&res[0][z], &res[1][z], 4) != 0;
			if ((z / 4) % (2 * W * W) < W * W)
				ch += memcmp(&res[0][z], (char *)up.p + z % (W * W * 8), 4) != 0;
		}
		bool uniq = true;
		for (auto &x : prev)
			uniq &= x != res[0];
		prev.push_back(res[0]);
		bad |= diff != 0;
		printf("%-22s pixels drawn %7zu, different %zu%s\n", v[i], ch, diff,
			   uniq ? "" : "  (same picture as another case)");
	}
	return bad;
}
