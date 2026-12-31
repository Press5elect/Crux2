// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// Crux2's ubershaders on a software Vulkan driver: each draw of draws.txt (make_shaders.py) with its own pixel
// shader and with the general one, over random textures, targets and constants. What they write must be the same
// but for a float's last bits: colour, the blend's second colour, depth, and the ordered views' images.
//
//   uber_test <work folder> <part> <parts>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#define VK(call) \
	do \
	{ \
		if (const VkResult r_ = (call); r_ != VK_SUCCESS) \
		{ \
			std::printf("ubershaders: FAILED (%s gives %d)\n", #call, r_); \
			std::exit(1); \
		} \
	} while (0)

static constexpr uint32_t N = 48, TEX = 64, LEVELS = 4, PIXELS = N * N;
static constexpr uint32_t ROUNDS = 2; // each with constants and pictures of its own

static VkPhysicalDevice s_gpu;
static VkDevice s_device;

struct Buffer
{
	VkBuffer buffer;
	uint8_t* map;
};
struct Image
{
	VkImage image;
	VkImageView view;
};

static uint32_t MemoryType(uint32_t bits, VkMemoryPropertyFlags want)
{
	VkPhysicalDeviceMemoryProperties p;
	vkGetPhysicalDeviceMemoryProperties(s_gpu, &p);
	for (uint32_t i = 0; i < p.memoryTypeCount; i++)
	{
		if ((bits & (1u << i)) && (p.memoryTypes[i].propertyFlags & want) == want)
			return i;
	}
	std::printf("ubershaders: FAILED (no memory type)\n");
	std::exit(1);
}

static Buffer MakeBuffer(VkDeviceSize size, VkBufferUsageFlags usage)
{
	Buffer b;
	VkBufferCreateInfo bi = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
	bi.size = size;
	bi.usage = usage;
	VK(vkCreateBuffer(s_device, &bi, nullptr, &b.buffer));
	VkMemoryRequirements r;
	vkGetBufferMemoryRequirements(s_device, b.buffer, &r);
	VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, r.size,
		MemoryType(r.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)};
	VkDeviceMemory m;
	VK(vkAllocateMemory(s_device, &ai, nullptr, &m));
	VK(vkBindBufferMemory(s_device, b.buffer, m, 0));
	VK(vkMapMemory(s_device, m, 0, VK_WHOLE_SIZE, 0, reinterpret_cast<void**>(&b.map)));
	return b;
}

static Image MakeImage(VkFormat format, uint32_t w, uint32_t h, uint32_t levels, VkImageUsageFlags usage, VkImageAspectFlags aspect)
{
	Image i;
	VkImageCreateInfo ci = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
	ci.imageType = VK_IMAGE_TYPE_2D;
	ci.format = format;
	ci.extent = {w, h, 1};
	ci.mipLevels = levels;
	ci.arrayLayers = 1;
	ci.samples = VK_SAMPLE_COUNT_1_BIT;
	ci.usage = usage | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
	VK(vkCreateImage(s_device, &ci, nullptr, &i.image));
	VkMemoryRequirements r;
	vkGetImageMemoryRequirements(s_device, i.image, &r);
	VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, r.size, MemoryType(r.memoryTypeBits, 0)};
	VkDeviceMemory m;
	VK(vkAllocateMemory(s_device, &ai, nullptr, &m));
	VK(vkBindImageMemory(s_device, i.image, m, 0));
	VkImageViewCreateInfo vi = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
	vi.image = i.image;
	vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
	vi.format = format;
	vi.subresourceRange = {aspect, 0, levels, 0, 1};
	VK(vkCreateImageView(s_device, &vi, nullptr, &i.view));
	return i;
}

static VkShaderModule Module(const std::string& path)
{
	std::ifstream f(path, std::ios::binary);
	const std::string code((std::istreambuf_iterator<char>(f)), {});
	if (code.empty())
	{
		std::printf("ubershaders: FAILED (%s is not there)\n", path.c_str());
		std::exit(1);
	}
	VkShaderModuleCreateInfo ci = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
	ci.codeSize = code.size();
	ci.pCode = reinterpret_cast<const uint32_t*>(code.data());
	VkShaderModule m;
	VK(vkCreateShaderModule(s_device, &ci, nullptr, &m));
	return m;
}

int main(int argc, char** argv)
{
	if (argc != 4)
		return 2;
	const std::string work = argv[1];
	const uint32_t part = std::atoi(argv[2]), parts = std::atoi(argv[3]);

	VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
	app.apiVersion = VK_API_VERSION_1_3;
	VkInstanceCreateInfo ici = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
	ici.pApplicationInfo = &app;
	VkInstance instance;
	VK(vkCreateInstance(&ici, nullptr, &instance));
	uint32_t count = 1;
	if (vkEnumeratePhysicalDevices(instance, &count, &s_gpu); count == 0)
	{
		std::printf("ubershaders: NOT RUN (no Vulkan driver)\n");
		return 0;
	}
	VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT interlock = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT};
	VkPhysicalDeviceVulkan13Features v13 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &interlock};
	VkPhysicalDeviceFeatures2 have = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &v13};
	vkGetPhysicalDeviceFeatures2(s_gpu, &have);
	const bool ordered = interlock.fragmentShaderPixelInterlock;
	interlock = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT};
	interlock.fragmentShaderPixelInterlock = VK_TRUE;
	v13 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, ordered ? &interlock : nullptr};
	v13.dynamicRendering = VK_TRUE;
	VkPhysicalDeviceFeatures features = {};
	features.fragmentStoresAndAtomics = VK_TRUE;
	features.independentBlend = VK_TRUE;
	const float priority = 1;
	VkDeviceQueueCreateInfo qci = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, 0, 1, &priority};
	const char* extension = VK_EXT_FRAGMENT_SHADER_INTERLOCK_EXTENSION_NAME;
	VkDeviceCreateInfo dci = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &v13};
	dci.queueCreateInfoCount = 1;
	dci.pQueueCreateInfos = &qci;
	dci.enabledExtensionCount = ordered ? 1 : 0;
	dci.ppEnabledExtensionNames = &extension;
	dci.pEnabledFeatures = &features;
	VK(vkCreateDevice(s_gpu, &dci, nullptr, &s_device));
	VkQueue queue;
	vkGetDeviceQueue(s_device, 0, 0, &queue);

	// Pictures: 0 texture, 1 palette, 2 target read, 3 depth read, 4 and 5 the ordered views, 6 to 8 the attachments.
	const VkFormat F = VK_FORMAT_R32G32B32A32_SFLOAT;
	const VkImageAspectFlags C = VK_IMAGE_ASPECT_COLOR_BIT, D = VK_IMAGE_ASPECT_DEPTH_BIT;
	const VkImageUsageFlags S = VK_IMAGE_USAGE_SAMPLED_BIT, O = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	const Image images[9] = {MakeImage(VK_FORMAT_R8G8B8A8_UNORM, TEX, TEX, LEVELS, S, C), MakeImage(VK_FORMAT_R8G8B8A8_UNORM, 256, 1, 1, S, C),
		MakeImage(F, N, N, 1, S, C), MakeImage(VK_FORMAT_R32_SFLOAT, N, N, 1, S, C), MakeImage(F, N, N, 1, VK_IMAGE_USAGE_STORAGE_BIT, C),
		MakeImage(VK_FORMAT_R32_SFLOAT, N, N, 1, VK_IMAGE_USAGE_STORAGE_BIT, C), MakeImage(F, N, N, 1, O, C), MakeImage(F, N, N, 1, O, C),
		MakeImage(VK_FORMAT_D32_SFLOAT, N, N, 1, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, D)};

	VkSamplerCreateInfo sci = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
	sci.magFilter = sci.minFilter = VK_FILTER_LINEAR;
	sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
	sci.maxLod = LEVELS;
	VkSampler sampler;
	VK(vkCreateSampler(s_device, &sci, nullptr, &sampler));

	const VkShaderStageFlags fs = VK_SHADER_STAGE_FRAGMENT_BIT;
	const VkDescriptorType sampled = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, storage = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
	const auto set_layout = [](std::vector<VkDescriptorSetLayoutBinding> b) {
		VkDescriptorSetLayoutCreateInfo ci = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, static_cast<uint32_t>(b.size()), b.data()};
		VkDescriptorSetLayout l;
		VK(vkCreateDescriptorSetLayout(s_device, &ci, nullptr, &l));
		return l;
	};
	const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 16}, {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 16}, {sampled, 64}, {storage, 32}};
	VkDescriptorPoolCreateInfo pci = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 16, 4, sizes};
	VkDescriptorPool pool;
	VK(vkCreateDescriptorPool(s_device, &pci, nullptr, &pool));
	const auto allocate = [&](VkDescriptorSetLayout l) {
		VkDescriptorSetAllocateInfo ai = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, pool, 1, &l};
		VkDescriptorSet s;
		VK(vkAllocateDescriptorSets(s_device, &ai, &s));
		return s;
	};

	const Buffer constants = MakeBuffer(4096, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
	const VkDescriptorSetLayout set0_layout = set_layout({{0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr},
		{1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, fs, nullptr}});
	const VkDescriptorSet set0 = allocate(set0_layout);
	for (uint32_t b = 0; b < 2; b++)
	{
		const VkDescriptorBufferInfo info = {constants.buffer, b * 2048, 2048};
		const VkWriteDescriptorSet w = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set0, b, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &info, nullptr};
		vkUpdateDescriptorSets(s_device, 1, &w, 0, nullptr);
	}
	// By (colour's ordered view, depth's).
	VkPipelineLayout layouts[2][2];
	VkDescriptorSet sets[2][2];
	for (uint32_t c = 0; c < 2; c++)
	{
		for (uint32_t d = 0; d < 2; d++)
		{
			const VkDescriptorSetLayout l = set_layout({{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, fs, nullptr}, {1, sampled, 1, fs, nullptr},
				{2, c ? storage : sampled, 1, fs, nullptr}, {3, d ? storage : sampled, 1, fs, nullptr}, {4, sampled, 1, fs, nullptr}});
			sets[c][d] = allocate(l);
			const Image* const from[5] = {&images[0], &images[1], &images[c ? 4 : 2], &images[d ? 5 : 3], &images[3]};
			for (uint32_t b = 0; b < 5; b++)
			{
				const VkDescriptorImageInfo info = {sampler, from[b]->view, VK_IMAGE_LAYOUT_GENERAL};
				const VkWriteDescriptorSet w = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sets[c][d], b, 0, 1,
					b == 0 ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER : ((b == 2 && c) || (b == 3 && d)) ? storage : sampled, &info, nullptr, nullptr};
				vkUpdateDescriptorSets(s_device, 1, &w, 0, nullptr);
			}
			const VkDescriptorSetLayout both[2] = {set0_layout, l};
			const VkPushConstantRange range = {fs, 0, 64};
			const VkPipelineLayoutCreateInfo li = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 2, both, 1, &range};
			VK(vkCreatePipelineLayout(s_device, &li, nullptr, &layouts[c][d]));
		}
	}

	const VkShaderModule vertex[2] = {Module(work + "/flat.vert.spv"), Module(work + "/smooth.vert.spv")};
	const auto pipeline = [&](VkShaderModule fragment, bool smooth, VkPipelineLayout layout) {
		const VkPipelineShaderStageCreateInfo stages[2] = {
			{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vertex[smooth], "main", nullptr},
			{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fragment, "main", nullptr}};
		const VkPipelineVertexInputStateCreateInfo vi = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
		const VkPipelineInputAssemblyStateCreateInfo ia = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_FALSE};
		const VkViewport viewport = {0, 0, N, N, 0, 1};
		const VkRect2D scissor = {{0, 0}, {N, N}};
		const VkPipelineViewportStateCreateInfo vp = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, &viewport, 1, &scissor};
		VkPipelineRasterizationStateCreateInfo rs = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
		rs.lineWidth = 1;
		VkPipelineMultisampleStateCreateInfo ms = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
		ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
		VkPipelineDepthStencilStateCreateInfo ds = {VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
		ds.depthTestEnable = ds.depthWriteEnable = VK_TRUE;
		ds.depthCompareOp = VK_COMPARE_OP_ALWAYS;
		VkPipelineColorBlendAttachmentState at[2] = {};
		at[0].colorWriteMask = at[1].colorWriteMask = 15;
		const VkPipelineColorBlendStateCreateInfo cb = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, nullptr, 0, VK_FALSE, VK_LOGIC_OP_COPY, 2, at, {}};
		const VkFormat formats[2] = {F, F};
		const VkPipelineRenderingCreateInfo ri = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, nullptr, 0, 2, formats, VK_FORMAT_D32_SFLOAT, VK_FORMAT_UNDEFINED};
		VkGraphicsPipelineCreateInfo ci = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri};
		ci.stageCount = 2;
		ci.pStages = stages;
		ci.pVertexInputState = &vi;
		ci.pInputAssemblyState = &ia;
		ci.pViewportState = &vp;
		ci.pRasterizationState = &rs;
		ci.pMultisampleState = &ms;
		ci.pDepthStencilState = &ds;
		ci.pColorBlendState = &cb;
		ci.layout = layout;
		VkPipeline p;
		VK(vkCreateGraphicsPipelines(s_device, VK_NULL_HANDLE, 1, &ci, nullptr, &p));
		return p;
	};

	// What the pictures are filled from each time, and what the results are read back to.
	const VkDeviceSize offsets_in[6] = {0, 65536, 131072, 262144, 131072, 262144};
	const Buffer in = MakeBuffer(1 << 19, VK_BUFFER_USAGE_TRANSFER_SRC_BIT), out = MakeBuffer(1 << 19, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
	VkCommandPoolCreateInfo cpi = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, 0};
	VkCommandPool commands;
	VK(vkCreateCommandPool(s_device, &cpi, nullptr, &commands));
	VkCommandBufferAllocateInfo cai = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, commands, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
	VkCommandBuffer cmd;
	VK(vkAllocateCommandBuffers(s_device, &cai, &cmd));

	// The five results: colour, second colour, depth, the ordered views' colour and depth.
	const uint32_t floats[5] = {4, 4, 1, 4, 1}, from[5] = {6, 7, 8, 4, 5};
	using Result = std::vector<std::vector<uint32_t>>;
	const auto draw = [&](VkPipeline p, bool c, bool d, const uint32_t* selector) {
		VkCommandBufferBeginInfo bi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
		VK(vkBeginCommandBuffer(cmd, &bi));
		for (uint32_t i = 0; i < 9; i++)
		{
			const VkImageMemoryBarrier b = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, nullptr, 0, VK_ACCESS_MEMORY_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED,
				VK_IMAGE_LAYOUT_GENERAL, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, images[i].image, {i == 8 ? D : C, 0, i == 0 ? LEVELS : 1, 0, 1}};
			vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
		}
		const auto wait = [&] {
			const VkMemoryBarrier b = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
			vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &b, 0, nullptr, 0, nullptr);
		};
		for (uint32_t i = 0; i < 6; i++)
		{
			for (uint32_t level = 0; level < (i == 0 ? LEVELS : 1); level++)
			{
				VkBufferImageCopy r = {};
				r.bufferOffset = offsets_in[i] + level * 16384;
				r.imageSubresource = {C, level, 0, 1};
				r.imageExtent = i == 0 ? VkExtent3D{TEX >> level, TEX >> level, 1} : i == 1 ? VkExtent3D{256, 1, 1} : VkExtent3D{N, N, 1};
				vkCmdCopyBufferToImage(cmd, in.buffer, images[i].image, VK_IMAGE_LAYOUT_GENERAL, 1, &r);
			}
		}
		wait();
		VkRenderingAttachmentInfo at[3] = {};
		for (uint32_t i = 0; i < 3; i++)
		{
			at[i].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
			at[i].imageView = images[6 + i].view;
			at[i].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
			at[i].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
			at[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			at[i].clearValue.color = {{-3.0f, -3.0f, -3.0f, -3.0f}}; // (a pixel no shader gives)
		}
		at[2].clearValue.depthStencil = {0.123f, 0};
		VkRenderingInfo ri = {VK_STRUCTURE_TYPE_RENDERING_INFO};
		ri.renderArea = {{0, 0}, {N, N}};
		ri.layerCount = 1;
		ri.colorAttachmentCount = 2;
		ri.pColorAttachments = at;
		ri.pDepthAttachment = &at[2];
		vkCmdBeginRendering(cmd, &ri);
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
		const VkDescriptorSet both[2] = {set0, sets[c][d]};
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layouts[c][d], 0, 2, both, 0, nullptr);
		vkCmdPushConstants(cmd, layouts[c][d], fs, 0, 64, selector);
		vkCmdDraw(cmd, 3, 1, 0, 0);
		vkCmdEndRendering(cmd);
		wait();
		VkDeviceSize at_byte = 0;
		for (uint32_t i = 0; i < 5; i++)
		{
			VkBufferImageCopy r = {};
			r.bufferOffset = at_byte;
			r.imageSubresource = {i == 2 ? D : C, 0, 0, 1};
			r.imageExtent = {N, N, 1};
			vkCmdCopyImageToBuffer(cmd, images[from[i]].image, VK_IMAGE_LAYOUT_GENERAL, out.buffer, 1, &r);
			at_byte += PIXELS * floats[i] * 4;
		}
		wait();
		VK(vkEndCommandBuffer(cmd));
		VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
		si.commandBufferCount = 1;
		si.pCommandBuffers = &cmd;
		VK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
		VK(vkQueueWaitIdle(queue));
		Result result(5);
		const uint32_t* o = reinterpret_cast<const uint32_t*>(out.map);
		for (uint32_t i = 0; i < 5; i++)
		{
			result[i].assign(o, o + PIXELS * floats[i]);
			o += PIXELS * floats[i];
		}
		return result;
	};

	std::ifstream list(work + "/draws.txt");
	std::string said_optimised;
	std::ifstream(work + "/optimised.txt") >> said_optimised;
	const bool optimised = said_optimised == "yes";
	std::map<std::string, VkPipeline> kinds;
	std::string line;
	uint32_t number = 0, tested = 0, differ = 0, rounded = 0, skipped = 0, plain = 0;
	double worst = 0;
	while (std::getline(list, line))
	{
		if (number++ % parts != part)
			continue;
		std::istringstream s(line);
		std::string own, key;
		uint32_t outputs, selector[16];
		s >> own >> key >> outputs;
		for (uint32_t& w : selector)
			s >> w;
		const bool iip = key[0] == '1', zwrite = key[1] == '1', c = key[4] == '1', d = key[5] != '0';
		if ((c || d) && !ordered)
		{
			skipped++;
			continue;
		}
		VkPipeline& general = kinds[key];
		if (!general)
			general = pipeline(Module(work + "/uber" + key + ".spv"), iip, layouts[c][d]);
		const VkShaderModule module = Module(work + "/" + own + ".spv");
		const VkPipeline special = pipeline(module, iip, layouts[c][d]);
		tested++;
		bool said = false;
		for (uint32_t round = 0; round < ROUNDS; round++)
		{
			std::mt19937 rng(number * 7919 + round);
			const auto f = [&rng](float a, float b) { return a + (b - a) * static_cast<float>(rng() % 65537) / 65536.0f; };
			const auto pick = [&rng](std::initializer_list<float> v) { return *(v.begin() + rng() % v.size()); };
			for (uint32_t i = 0; i < 65536 + 1024; i++)
				in.map[i] = static_cast<uint8_t>((rng() % 3) ? rng() >> 8 : ((rng() >> 5) & 1) ? 128 : 0);
			float* const rt = reinterpret_cast<float*>(in.map + offsets_in[2]);
			float* const zs = reinterpret_cast<float*>(in.map + offsets_in[3]);
			for (uint32_t i = 0; i < PIXELS * 4; i++)
				rt[i] = static_cast<float>((rng() % 4) ? rng() % 256 : ((rng() >> 5) & 1) ? 128 : 0) / 255.0f;
			for (uint32_t i = 0; i < PIXELS; i++)
				zs[i] = f(0, 1);

			float* const v = reinterpret_cast<float*>(constants.map);
			const float q = f(0.4f, 1.0f);
			for (uint32_t i = 0; i < 3; i++)
			{
				const float w = q * f(0.8f, 1.2f);
				const float t[4] = {f(-0.5f, 2) * w, f(-0.5f, 2) * w, f(0, 255), w}, ti[4] = {f(-0.5f, 2), f(-0.5f, 2), f(-32, 1500), f(-32, 1500)};
				const float rest[4] = {f(-1, 1), static_cast<float>(rng() & 1), f(0, 1), 0};
				for (uint32_t j = 0; j < 4; j++)
				{
					v[i * 4 + j] = t[j];
					v[12 + i * 4 + j] = ti[j];
					v[24 + i * 4 + j] = std::floor(f(0, j == 3 ? 256 : 256));
					v[36 + i * 4 + j] = rest[j];
				}
			}
			v[37] = static_cast<float>(rng() & 1);
			// cb1, in its order.
			float* cb = reinterpret_cast<float*>(constants.map + 2048);
			const auto put = [&cb](std::initializer_list<float> values) { for (const float x : values) *cb++ = x; };
			const auto bits = [&cb](std::initializer_list<uint_fast32_t> values) { for (const uint_fast32_t x : values) { const uint32_t y = static_cast<uint32_t>(x); std::memcpy(cb++, &y, 4); } };
			const float size = TEX, scale = pick({1, 2, 3});
			put({f(0, 255), f(0, 255), f(0, 255), std::floor(f(0, 256))}); // FogColor, AREF
			put({size, size, size, size}); // WH
			put({pick({0, 128, 255}) / 255.0f, pick({0, 128, 255}) / 255.0f, f(0.3f, 1), f(0, 2)}); // TA, MaxDepthPS, Af
			bits({rng() & 255, rng() & 255, rng() & 255, rng() & 255}); // FbMask
			put({-0.5f / size, -0.5f / size, 0.5f / size, 0.5f / size}); // HalfTexel
			if (rng() & 1)
				put({f(0, 0.4f), f(0, 0.4f), f(0.5f, 1), f(0.5f, 1)}); // MinMax
			else
				bits({rng() & 63, rng() & 63, rng() & 63, rng() & 63});
			put({f(0, 3), f(0, 2), f(-1, 1), LEVELS - 1.0f}); // LODParams
			put({f(0, 20), f(0, 20), f(24, 64), f(24, 64)}); // STRange
			bits({rng() & 255, rng() & 7, rng() & 255, rng() & 7}); // ChannelShuffle
			put({f(0, 8), f(0, 8), f(-0.1f, 0.1f), f(-0.1f, 0.1f), pick({1, 0.5f}), pick({1, 0.5f})}); // ChannelShuffleOffset, TC_OffsetHack, STScale
			put({0, 0}); // (the matrix is at 16 bytes)
			for (uint32_t i = 0; i < 16; i++)
				put({static_cast<float>(static_cast<int>(rng() % 8) - 4)}); // DitherMatrix
			put({scale, 1 / scale, 0, 0, f(0.5f, 4), 0, 0, 0});

			// (own shaders that were not optimised divide where the general one multiplies)
			const bool bits_may_differ = !optimised || line.find("PS_BLEND_HW=") != std::string::npos;
			const Result a = draw(special, c, d, selector), b = draw(general, c, d, selector);
			const bool looked[5] = {!c && outputs >= 1, !c && outputs == 2, !d, c, d};
			const char* const names[5] = {"colour", "second colour", "depth", "ordered colour", "ordered depth"};
			for (uint32_t i = 0; i < 5; i++)
			{
				if (!looked[i])
					continue;
				uint32_t wrong = 0, first = 0, last_bits = 0, at = 0;
				float bit_x = 0, bit_y = 0;
				double most = 0;
				for (uint32_t j = 0; j < a[i].size(); j++)
				{
					float x, y;
					std::memcpy(&x, &a[i][j], 4);
					std::memcpy(&y, &b[i][j], 4);
					if (x == y || (std::isnan(x) && std::isnan(y)))
						continue;
					// The last bit of a float, where the optimiser joins a hardware blend's own factor to the last one.
					// Not elsewhere: mixed blending's values are often just between two of the target's levels, and
					// the last bit is a whole level there (one value in a hundred is let through).
					if (std::abs(x - y) <= 1e-6f * std::max(1.0f, std::abs(x)))
					{
						rounded++;
						last_bits++;
						at = j;
						bit_x = x, bit_y = y;
						continue;
					}
					if (!wrong++)
						first = j;
					most = std::max(most, std::isfinite(x - y) ? std::abs(static_cast<double>(x) - y) : 1e9);
				}
				if (!bits_may_differ && last_bits > a[i].size() / 100)
				{
					if (!said)
						std::printf("  %s of %s: the last bit of %u of %zu values differs (%u: %.9g, with the general shader %.9g)\n   %s\n", names[i],
							own.c_str(), last_bits, a[i].size(), at, bit_x, bit_y, line.substr(line.find('|') + 2).c_str());
					said = true;
				}
				if (wrong)
				{
					float x, y;
					std::memcpy(&x, &a[i][first], 4);
					std::memcpy(&y, &b[i][first], 4);
					worst = std::max(worst, most);
					if (!said)
						std::printf("  %s of %s: %u of %zu values differ, by %g at most (%u: %.9g, with the general shader %.9g)\n   %s\n", names[i],
							own.c_str(), wrong, a[i].size(), most, first, x, y, line.substr(line.find('|') + 2).c_str());
					said = true;
				}
			}
			// (That the draw did something: not all of it as it was cleared.)
			if (round == 0 && !c && outputs && std::all_of(a[0].begin(), a[0].end(), [](uint32_t x) { return x == 0xC0400000u; }))
				plain++;
			(void)zwrite;
		}
		differ += said;
		vkDestroyPipeline(s_device, special, nullptr);
		vkDestroyShaderModule(s_device, module, nullptr);
	}
	std::printf("ubershaders %u/%u: %u draws, %u with a difference (at most %g)%s; %u drew nothing, %u values differ in a float's last bits%s\n", part + 1, parts, tested, differ, worst,
		differ ? ": FAILED" : "", plain, rounded, skipped ? "; the ordered views NOT RUN (the driver has none)" : "");
	std::fflush(stdout);
	std::_Exit(differ ? 1 : 0);
}
