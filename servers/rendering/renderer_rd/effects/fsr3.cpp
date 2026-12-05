/**************************************************************************/
/*  fsr3.cpp                                                              */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including   */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "fsr3.h"

#include "servers/rendering/renderer_rd/storage_rd/material_storage.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"

using namespace RendererRD;

#ifndef _MSC_VER
#include <cwchar>
#define wcscpy_s wcscpy
#endif

// Context flags every pipeline is compiled for (see the general defines in the FSR3Effect constructor).
static constexpr uint32_t FSR3_CONTEXT_FLAGS = FFX_FSR3UPSCALER_ENABLE_HIGH_DYNAMIC_RANGE | FFX_FSR3UPSCALER_ENABLE_DEPTH_INVERTED;

static RD::TextureType ffx_resource_type_to_rd_texture_type(FfxResourceType p_type) {
	switch (p_type) {
		case FFX_RESOURCE_TYPE_TEXTURE1D:
			return RD::TEXTURE_TYPE_1D;
		case FFX_RESOURCE_TYPE_TEXTURE2D:
			return RD::TEXTURE_TYPE_2D;
		case FFX_RESOURCE_TYPE_TEXTURE3D:
			return RD::TEXTURE_TYPE_3D;
		default:
			return RD::TEXTURE_TYPE_MAX;
	}
}

static FfxResourceType rd_texture_type_to_ffx_resource_type(RD::TextureType p_type) {
	switch (p_type) {
		case RD::TEXTURE_TYPE_1D:
			return FFX_RESOURCE_TYPE_TEXTURE1D;
		case RD::TEXTURE_TYPE_2D:
			return FFX_RESOURCE_TYPE_TEXTURE2D;
		case RD::TEXTURE_TYPE_3D:
			return FFX_RESOURCE_TYPE_TEXTURE3D;
		default:
			return FFX_RESOURCE_TYPE_BUFFER;
	}
}

static RD::DataFormat ffx_surface_format_to_rd_format(FfxSurfaceFormat p_format) {
	switch (p_format) {
		case FFX_SURFACE_FORMAT_R32G32B32A32_TYPELESS:
			return RD::DATA_FORMAT_R32G32B32A32_SFLOAT;
		case FFX_SURFACE_FORMAT_R32G32B32A32_FLOAT:
			return RD::DATA_FORMAT_R32G32B32A32_SFLOAT;
		case FFX_SURFACE_FORMAT_R16G16B16A16_FLOAT:
			return RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
		case FFX_SURFACE_FORMAT_R32G32_FLOAT:
			return RD::DATA_FORMAT_R32G32_SFLOAT;
		case FFX_SURFACE_FORMAT_R32_UINT:
			return RD::DATA_FORMAT_R32_UINT;
		case FFX_SURFACE_FORMAT_R8G8B8A8_TYPELESS:
			return RD::DATA_FORMAT_R8G8B8A8_UNORM;
		case FFX_SURFACE_FORMAT_R8G8B8A8_UNORM:
			return RD::DATA_FORMAT_R8G8B8A8_UNORM;
		case FFX_SURFACE_FORMAT_R11G11B10_FLOAT:
			return RD::DATA_FORMAT_B10G11R11_UFLOAT_PACK32;
		case FFX_SURFACE_FORMAT_R16G16_FLOAT:
			return RD::DATA_FORMAT_R16G16_SFLOAT;
		case FFX_SURFACE_FORMAT_R16G16_UINT:
			return RD::DATA_FORMAT_R16G16_UINT;
		case FFX_SURFACE_FORMAT_R16_FLOAT:
			return RD::DATA_FORMAT_R16_SFLOAT;
		case FFX_SURFACE_FORMAT_R16_UINT:
			return RD::DATA_FORMAT_R16_UINT;
		case FFX_SURFACE_FORMAT_R16_UNORM:
			return RD::DATA_FORMAT_R16_UNORM;
		case FFX_SURFACE_FORMAT_R16_SNORM:
			return RD::DATA_FORMAT_R16_SNORM;
		case FFX_SURFACE_FORMAT_R8_UNORM:
			return RD::DATA_FORMAT_R8_UNORM;
		case FFX_SURFACE_FORMAT_R8_UINT:
			return RD::DATA_FORMAT_R8_UINT;
		case FFX_SURFACE_FORMAT_R8G8_UNORM:
			return RD::DATA_FORMAT_R8G8_UNORM;
		case FFX_SURFACE_FORMAT_R32_FLOAT:
			return RD::DATA_FORMAT_R32_SFLOAT;
		default:
			return RD::DATA_FORMAT_MAX;
	}
}

static FfxSurfaceFormat rd_format_to_ffx_surface_format(RD::DataFormat p_format) {
	switch (p_format) {
		case RD::DATA_FORMAT_R32G32B32A32_SFLOAT:
			return FFX_SURFACE_FORMAT_R32G32B32A32_FLOAT;
		case RD::DATA_FORMAT_R16G16B16A16_SFLOAT:
			return FFX_SURFACE_FORMAT_R16G16B16A16_FLOAT;
		case RD::DATA_FORMAT_R32G32_SFLOAT:
			return FFX_SURFACE_FORMAT_R32G32_FLOAT;
		case RD::DATA_FORMAT_R32_UINT:
			return FFX_SURFACE_FORMAT_R32_UINT;
		case RD::DATA_FORMAT_R8G8B8A8_UNORM:
			return FFX_SURFACE_FORMAT_R8G8B8A8_UNORM;
		case RD::DATA_FORMAT_B10G11R11_UFLOAT_PACK32:
			return FFX_SURFACE_FORMAT_R11G11B10_FLOAT;
		case RD::DATA_FORMAT_R16G16_SFLOAT:
			return FFX_SURFACE_FORMAT_R16G16_FLOAT;
		case RD::DATA_FORMAT_R16G16_UINT:
			return FFX_SURFACE_FORMAT_R16G16_UINT;
		case RD::DATA_FORMAT_R16_SFLOAT:
			return FFX_SURFACE_FORMAT_R16_FLOAT;
		case RD::DATA_FORMAT_R16_UINT:
			return FFX_SURFACE_FORMAT_R16_UINT;
		case RD::DATA_FORMAT_R16_UNORM:
			return FFX_SURFACE_FORMAT_R16_UNORM;
		case RD::DATA_FORMAT_R16_SNORM:
			return FFX_SURFACE_FORMAT_R16_SNORM;
		case RD::DATA_FORMAT_R8_UNORM:
			return FFX_SURFACE_FORMAT_R8_UNORM;
		case RD::DATA_FORMAT_R8_UINT:
			return FFX_SURFACE_FORMAT_R8_UINT;
		case RD::DATA_FORMAT_R8G8_UNORM:
			return FFX_SURFACE_FORMAT_R8G8_UNORM;
		case RD::DATA_FORMAT_R32_SFLOAT:
			return FFX_SURFACE_FORMAT_R32_FLOAT;
		default:
			return FFX_SURFACE_FORMAT_UNKNOWN;
	}
}

static uint32_t ffx_usage_to_rd_usage_flags(uint32_t p_flags, RD::DataFormat p_format) {
	uint32_t ret = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_CAN_UPDATE_BIT;

	if (p_flags & FFX_RESOURCE_USAGE_RENDERTARGET) {
		ret |= RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
	}

	if (p_flags & FFX_RESOURCE_USAGE_UAV) {
		ret |= RD::TEXTURE_USAGE_STORAGE_BIT;
		ret |= RD::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
		ret |= RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;

		// The shaders use image atomics on the 32-bit integer targets (reconstructed depth, SPD counter); Metal
		// needs the texture created for them.
		if (p_format == RD::DATA_FORMAT_R32_UINT && RD::get_singleton()->texture_is_format_supported_for_usage(p_format, RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_STORAGE_ATOMIC_BIT)) {
			ret |= RD::TEXTURE_USAGE_STORAGE_ATOMIC_BIT;
		}
	}

	return ret;
}

static FSR3Context::Scratch &get_scratch(FfxInterface *p_backend_interface) {
	return *reinterpret_cast<FSR3Context::Scratch *>(p_backend_interface->scratchBuffer);
}

static FfxVersionNumber get_sdk_version_rd(FfxInterface *p_backend_interface) {
	return FFX_SDK_MAKE_VERSION(1, 1, 4);
}

static FfxErrorCode get_effect_gpu_memory_usage_rd(FfxInterface *p_backend_interface, FfxUInt32 p_effect_context_id, FfxEffectMemoryUsage *r_usage) {
	ERR_FAIL_NULL_V(r_usage, FFX_ERROR_INVALID_POINTER);
	*r_usage = {};
	return FFX_OK;
}

static FfxErrorCode create_backend_context_rd(FfxInterface *p_backend_interface, FfxEffect p_effect, FfxEffectBindlessConfig *p_bindless_config, FfxUInt32 *r_effect_context_id) {
	FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);

	// Store pointer to the device common to all contexts.
	scratch.device = p_backend_interface->device;

	// Create a ring buffer of uniform buffers.
	for (uint32_t i = 0; i < FSR3_UBO_RING_BUFFER_SIZE; i++) {
		scratch.ubo_ring_buffer[i] = RD::get_singleton()->uniform_buffer_create(FSR3_CONSTANT_MAX_UINT32 * sizeof(uint32_t));
		ERR_FAIL_COND_V(scratch.ubo_ring_buffer[i].is_null(), FFX_ERROR_BACKEND_API_ERROR);
	}

	if (r_effect_context_id != nullptr) {
		*r_effect_context_id = 0;
	}

	return FFX_OK;
}

static FfxErrorCode get_device_capabilities_rd(FfxInterface *p_backend_interface, FfxDeviceCapabilities *r_device_capabilities) {
	FSR3Effect::Device &effect_device = *reinterpret_cast<FSR3Effect::Device *>(p_backend_interface->device);
	*r_device_capabilities = effect_device.capabilities;
	return FFX_OK;
}

static FfxErrorCode destroy_backend_context_rd(FfxInterface *p_backend_interface, FfxUInt32 p_effect_context_id) {
	FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);

	for (uint32_t i = 0; i < FSR3_UBO_RING_BUFFER_SIZE; i++) {
		if (scratch.ubo_ring_buffer[i].is_valid()) {
			RD::get_singleton()->free_rid(scratch.ubo_ring_buffer[i]);
			scratch.ubo_ring_buffer[i] = RID();
		}
	}

	return FFX_OK;
}

static FfxErrorCode create_resource_rd(FfxInterface *p_backend_interface, const FfxCreateResourceDescription *p_create_resource_description, FfxUInt32 p_effect_context_id, FfxResourceInternal *r_resource) {
	// The upscaler only asks for default heap textures; RD does not expose heaps.
	ERR_FAIL_COND_V(p_create_resource_description->heapType != FFX_HEAP_TYPE_DEFAULT, FFX_ERROR_INVALID_ARGUMENT);

	RenderingDevice *rd = RD::get_singleton();
	FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
	FfxResourceDescription res_desc = p_create_resource_description->resourceDescription;

	ERR_FAIL_COND_V(res_desc.type != FFX_RESOURCE_TYPE_TEXTURE1D && res_desc.type != FFX_RESOURCE_TYPE_TEXTURE2D && res_desc.type != FFX_RESOURCE_TYPE_TEXTURE3D, FFX_ERROR_INVALID_ARGUMENT);

	if (res_desc.mipCount == 0) {
		// Mipmap count must be derived from the resource's dimensions.
		res_desc.mipCount = uint32_t(1 + std::floor(std::log2(MAX(MAX(res_desc.width, res_desc.height), res_desc.depth))));
	}

	const RD::DataFormat format = ffx_surface_format_to_rd_format(res_desc.format);
	ERR_FAIL_COND_V(format == RD::DATA_FORMAT_MAX, FFX_ERROR_INVALID_ARGUMENT);

	Vector<PackedByteArray> initial_data;
	const FfxResourceInitData &init = p_create_resource_description->initData;
	if (init.type != FFX_RESOURCE_INIT_DATA_TYPE_UNINITIALIZED && init.size > 0) {
		// Only the single-mip textures the SDK initializes (LUT, defaults, counter) arrive here; the data covers
		// the whole texture.
		ERR_FAIL_COND_V(res_desc.mipCount != 1, FFX_ERROR_INVALID_ARGUMENT);
		PackedByteArray byte_array;
		byte_array.resize(init.size);
		if (init.type == FFX_RESOURCE_INIT_DATA_TYPE_BUFFER) {
			memcpy(byte_array.ptrw(), init.buffer, init.size);
		} else {
			memset(byte_array.ptrw(), init.value, init.size);
		}
		initial_data.push_back(byte_array);
	}

	RD::TextureFormat texture_format;
	texture_format.texture_type = ffx_resource_type_to_rd_texture_type(res_desc.type);
	texture_format.format = format;
	texture_format.usage_bits = ffx_usage_to_rd_usage_flags(p_create_resource_description->resourceDescription.usage, format);
	texture_format.width = res_desc.width;
	texture_format.height = res_desc.height;
	texture_format.depth = res_desc.depth;
	texture_format.mipmaps = res_desc.mipCount;
	texture_format.is_discardable = true;

	RID texture = rd->texture_create(texture_format, RD::TextureView(), initial_data);
	ERR_FAIL_COND_V(texture.is_null(), FFX_ERROR_BACKEND_API_ERROR);

	rd->set_resource_name(texture, String(p_create_resource_description->name));

	// Add the resource to the storage and use the internal index to reference it.
	r_resource->internalIndex = scratch.resources.add(texture, false, p_create_resource_description->id, res_desc);

	return FFX_OK;
}

static FfxErrorCode register_resource_rd(FfxInterface *p_backend_interface, const FfxResource *p_in_resource, FfxUInt32 p_effect_context_id, FfxResourceInternal *r_resource) {
	if (p_in_resource->resource == nullptr) {
		// Null resource case.
		r_resource->internalIndex = -1;
		return FFX_OK;
	}

	FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
	const RID &rid = *reinterpret_cast<const RID *>(p_in_resource->resource);
	ERR_FAIL_COND_V(rid.is_null(), FFX_ERROR_INVALID_ARGUMENT);

	// Add the resource to the storage and use the internal index to reference it.
	r_resource->internalIndex = scratch.resources.add(rid, true, FSR3Context::RESOURCE_ID_DYNAMIC, p_in_resource->description);

	return FFX_OK;
}

static FfxResource get_resource_rd(FfxInterface *p_backend_interface, FfxResourceInternal p_resource) {
	FfxResource res = {};
	if (p_resource.internalIndex >= 0) {
		FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
		res.resource = &scratch.resources.rids[p_resource.internalIndex];
		res.description = scratch.resources.descriptions[p_resource.internalIndex];
	}
	return res;
}

static FfxErrorCode unregister_resources_rd(FfxInterface *p_backend_interface, FfxCommandList p_command_list, FfxUInt32 p_effect_context_id) {
	FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
	LocalVector<uint32_t> dynamic_list_copy(scratch.resources.dynamic_list);
	for (uint32_t i : dynamic_list_copy) {
		scratch.resources.remove(i);
	}

	return FFX_OK;
}

static FfxErrorCode register_static_resource_rd(FfxInterface *p_backend_interface, const FfxStaticResourceDescription *p_desc, FfxUInt32 p_effect_context_id) {
	// Only used with bindless configurations, which this backend does not create.
	return FFX_ERROR_BACKEND_API_ERROR;
}

static FfxResourceDescription get_resource_description_rd(FfxInterface *p_backend_interface, FfxResourceInternal p_resource) {
	if (p_resource.internalIndex >= 0) {
		FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
		return scratch.resources.descriptions[p_resource.internalIndex];
	} else {
		return {};
	}
}

static FfxErrorCode destroy_resource_rd(FfxInterface *p_backend_interface, FfxResourceInternal p_resource, FfxUInt32 p_effect_context_id) {
	if (p_resource.internalIndex >= 0) {
		FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
		if (scratch.resources.rids[p_resource.internalIndex].is_valid()) {
			for (const RID &slice : scratch.resources.mip_slice_rids[p_resource.internalIndex]) {
				if (slice.is_valid()) {
					RD::get_singleton()->free_rid(slice);
				}
			}
			RD::get_singleton()->free_rid(scratch.resources.rids[p_resource.internalIndex]);
			scratch.resources.remove(p_resource.internalIndex);
		}
	}

	return FFX_OK;
}

static FfxErrorCode stage_constant_buffer_data_rd(FfxInterface *p_backend_interface, void *p_data, FfxUInt32 p_size, FfxConstantBuffer *r_constant_buffer) {
	FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
	ERR_FAIL_COND_V(p_size > FSR3_CONSTANT_MAX_UINT32 * sizeof(uint32_t) || (p_size % sizeof(uint32_t)) != 0, FFX_ERROR_OUT_OF_RANGE);

	// The SDK stages its constants before scheduling the jobs of a dispatch and the jobs only point at them; a
	// dispatch stages at most 4, so a ring of 8 keeps them alive until the jobs are executed.
	uint32_t *slot = scratch.constant_staging[scratch.constant_staging_index];
	scratch.constant_staging_index = (scratch.constant_staging_index + 1) % FSR3_CONSTANT_STAGING_SLOTS;
	memcpy(slot, p_data, p_size);

	r_constant_buffer->data = slot;
	r_constant_buffer->num32BitEntries = p_size / sizeof(uint32_t);
	return FFX_OK;
}

static FfxErrorCode create_pipeline_rd(FfxInterface *p_backend_interface, FfxEffect p_effect, FfxPass p_pass, uint32_t p_permutation_options, const FfxPipelineDescription *p_pipeline_description, FfxUInt32 p_effect_context_id, FfxPipelineState *r_pipeline) {
	ERR_FAIL_COND_V(p_effect != FFX_EFFECT_FSR3UPSCALER, FFX_ERROR_INVALID_ARGUMENT);
	ERR_FAIL_INDEX_V(uint32_t(p_pass), uint32_t(FFX_FSR3UPSCALER_PASS_COUNT), FFX_ERROR_INVALID_ARGUMENT);
	// The shaders are compiled for one set of context options.
	ERR_FAIL_COND_V((p_pipeline_description->contextFlags & (FSR3_CONTEXT_FLAGS | FFX_FSR3UPSCALER_ENABLE_DISPLAY_RESOLUTION_MOTION_VECTORS | FFX_FSR3UPSCALER_ENABLE_MOTION_VECTORS_JITTER_CANCELLATION)) != FSR3_CONTEXT_FLAGS, FFX_ERROR_INVALID_ARGUMENT);

	FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
	FSR3Effect::Device &device = *reinterpret_cast<FSR3Effect::Device *>(scratch.device);
	FSR3Effect::Pass &effect_pass = device.passes[p_pass];
	ERR_FAIL_NULL_V(effect_pass.shader, FFX_ERROR_INVALID_ARGUMENT);

	if (effect_pass.pipeline.pipeline_rid.is_null()) {
		// Create pipeline for the device if it hasn't been created yet.
		effect_pass.root_signature.shader_rid = effect_pass.shader->version_get_shader(effect_pass.shader_version, effect_pass.shader_variant);
		ERR_FAIL_COND_V(effect_pass.root_signature.shader_rid.is_null(), FFX_ERROR_BACKEND_API_ERROR);

		effect_pass.pipeline.pipeline_rid = RD::get_singleton()->compute_pipeline_create(effect_pass.root_signature.shader_rid);
		ERR_FAIL_COND_V(effect_pass.pipeline.pipeline_rid.is_null(), FFX_ERROR_BACKEND_API_ERROR);
	}

	// While this is not their intended use, we use the pipeline and root signature pointers to store the
	// RIDs to the pipeline and shader that RD needs for the compute pipeline.
	r_pipeline->pipeline = reinterpret_cast<FfxPipeline>(&effect_pass.pipeline);
	r_pipeline->rootSignature = reinterpret_cast<FfxRootSignature>(&effect_pass.root_signature);
	r_pipeline->passId = p_pass;

	r_pipeline->srvTextureCount = effect_pass.sampled_bindings.size();
	ERR_FAIL_COND_V(r_pipeline->srvTextureCount > FFX_MAX_NUM_SRVS, FFX_ERROR_OUT_OF_RANGE);
	memcpy(r_pipeline->srvTextureBindings, effect_pass.sampled_bindings.ptr(), sizeof(FfxResourceBinding) * r_pipeline->srvTextureCount);

	r_pipeline->uavTextureCount = effect_pass.storage_bindings.size();
	ERR_FAIL_COND_V(r_pipeline->uavTextureCount > FFX_MAX_NUM_UAVS, FFX_ERROR_OUT_OF_RANGE);
	memcpy(r_pipeline->uavTextureBindings, effect_pass.storage_bindings.ptr(), sizeof(FfxResourceBinding) * r_pipeline->uavTextureCount);

	r_pipeline->constCount = effect_pass.uniform_bindings.size();
	ERR_FAIL_COND_V(r_pipeline->constCount > FFX_MAX_NUM_CONST_BUFFERS, FFX_ERROR_OUT_OF_RANGE);
	memcpy(r_pipeline->constantBufferBindings, effect_pass.uniform_bindings.ptr(), sizeof(FfxResourceBinding) * r_pipeline->constCount);

	r_pipeline->srvBufferCount = 0;
	r_pipeline->uavBufferCount = 0;
	r_pipeline->staticTextureSrvCount = 0;
	r_pipeline->staticBufferSrvCount = 0;
	r_pipeline->staticTextureUavCount = 0;
	r_pipeline->staticBufferUavCount = 0;

	wcscpy_s(r_pipeline->name, p_pipeline_description->name);

	return FFX_OK;
}

static FfxErrorCode destroy_pipeline_rd(FfxInterface *p_backend_interface, FfxPipelineState *p_pipeline, FfxUInt32 p_effect_context_id) {
	// The pipelines belong to the effect and outlive the contexts (the SDK destroys them with each context).
	return FFX_OK;
}

static FfxErrorCode schedule_gpu_job_rd(FfxInterface *p_backend_interface, const FfxGpuJobDescription *p_job) {
	ERR_FAIL_NULL_V(p_backend_interface, FFX_ERROR_INVALID_ARGUMENT);
	ERR_FAIL_NULL_V(p_job, FFX_ERROR_INVALID_ARGUMENT);

	FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
	scratch.gpu_jobs.push_back(*p_job);

	return FFX_OK;
}

static FfxErrorCode execute_gpu_job_clear_float_rd(FSR3Context::Scratch &p_scratch, const FfxClearFloatJobDescription &p_job) {
	ERR_FAIL_INDEX_V(p_job.target.internalIndex, int32_t(p_scratch.resources.size()), FFX_ERROR_INVALID_ARGUMENT);
	RID resource = p_scratch.resources.rids[p_job.target.internalIndex];
	FfxResourceDescription &desc = p_scratch.resources.descriptions[p_job.target.internalIndex];

	ERR_FAIL_COND_V(desc.type == FFX_RESOURCE_TYPE_BUFFER, FFX_ERROR_INVALID_ARGUMENT);

	// Integer targets (reconstructed depth, SPD counter) are only cleared to 0, whose float bits are the same.
	Color color(p_job.color[0], p_job.color[1], p_job.color[2], p_job.color[3]);
	RD::get_singleton()->texture_clear(resource, color, 0, MAX(desc.mipCount, 1u), 0, 1);

	return FFX_OK;
}

static FfxErrorCode execute_gpu_job_copy_rd(FSR3Context::Scratch &p_scratch, const FfxCopyJobDescription &p_job) {
	RID src = p_scratch.resources.rids[p_job.src.internalIndex];
	RID dst = p_scratch.resources.rids[p_job.dst.internalIndex];
	FfxResourceDescription &src_desc = p_scratch.resources.descriptions[p_job.src.internalIndex];
	FfxResourceDescription &dst_desc = p_scratch.resources.descriptions[p_job.dst.internalIndex];

	ERR_FAIL_COND_V(src_desc.type == FFX_RESOURCE_TYPE_BUFFER, FFX_ERROR_INVALID_ARGUMENT);
	ERR_FAIL_COND_V(dst_desc.type == FFX_RESOURCE_TYPE_BUFFER, FFX_ERROR_INVALID_ARGUMENT);

	for (uint32_t mip_level = 0; mip_level < src_desc.mipCount; mip_level++) {
		RD::get_singleton()->texture_copy(src, dst, Vector3(0, 0, 0), Vector3(0, 0, 0), Vector3(src_desc.width, src_desc.height, src_desc.depth), mip_level, mip_level, 0, 0);
	}

	return FFX_OK;
}

static FfxErrorCode execute_gpu_job_compute_rd(FSR3Context::Scratch &p_scratch, const FfxComputeJobDescription &p_job) {
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL_V(uniform_set_cache, FFX_ERROR_BACKEND_API_ERROR);

	FSR3Effect::RootSignature &root_signature = *reinterpret_cast<FSR3Effect::RootSignature *>(p_job.pipeline.rootSignature);
	ERR_FAIL_COND_V(root_signature.shader_rid.is_null(), FFX_ERROR_INVALID_ARGUMENT);

	FSR3Effect::Pipeline &backend_pipeline = *reinterpret_cast<FSR3Effect::Pipeline *>(p_job.pipeline.pipeline);
	ERR_FAIL_COND_V(backend_pipeline.pipeline_rid.is_null(), FFX_ERROR_INVALID_ARGUMENT);

	thread_local LocalVector<RD::Uniform> compute_uniforms;
	compute_uniforms.clear();

	const int32_t resource_count = int32_t(p_scratch.resources.size());

	for (uint32_t i = 0; i < p_job.pipeline.srvTextureCount; i++) {
		const int32_t index = p_job.srvTextures[i].resource.internalIndex;
		ERR_FAIL_INDEX_V_MSG(index, resource_count, FFX_ERROR_INVALID_ARGUMENT, vformat("FSR3: no resource for sampled binding %d of pass %d.", p_job.pipeline.srvTextureBindings[i].slotIndex, p_job.pipeline.passId));
		RD::Uniform texture_uniform(RD::UNIFORM_TYPE_TEXTURE, p_job.pipeline.srvTextureBindings[i].slotIndex, p_scratch.resources.rids[index]);
		compute_uniforms.push_back(texture_uniform);
	}

	for (uint32_t i = 0; i < p_job.pipeline.uavTextureCount; i++) {
		const int32_t index = p_job.uavTextures[i].resource.internalIndex;
		ERR_FAIL_INDEX_V_MSG(index, resource_count, FFX_ERROR_INVALID_ARGUMENT, vformat("FSR3: no resource for storage binding %d of pass %d.", p_job.pipeline.uavTextureBindings[i].slotIndex, p_job.pipeline.passId));
		RID image_rid = p_scratch.resources.rids[index];
		const uint32_t mip = p_job.uavTextures[i].mip;

		RD::Uniform storage_uniform;
		storage_uniform.uniform_type = RD::UNIFORM_TYPE_IMAGE;
		storage_uniform.binding = p_job.pipeline.uavTextureBindings[i].slotIndex;

		if (mip > 0 || p_scratch.resources.descriptions[index].mipCount > 1) {
			// A storage image binds one mip: textures with a mip chain are bound through per-mip views.
			LocalVector<RID> &mip_slice_rids = p_scratch.resources.mip_slice_rids[index];
			if (mip_slice_rids.is_empty()) {
				mip_slice_rids.resize(p_scratch.resources.descriptions[index].mipCount);
			}

			ERR_FAIL_COND_V(mip >= mip_slice_rids.size(), FFX_ERROR_INVALID_ARGUMENT);

			if (mip_slice_rids[mip].is_null()) {
				mip_slice_rids[mip] = RD::get_singleton()->texture_create_shared_from_slice(RD::TextureView(), image_rid, 0, mip);
			}

			ERR_FAIL_COND_V(mip_slice_rids[mip].is_null(), FFX_ERROR_BACKEND_API_ERROR);

			storage_uniform.append_id(mip_slice_rids[mip]);
		} else {
			storage_uniform.append_id(image_rid);
		}

		compute_uniforms.push_back(storage_uniform);
	}

	for (uint32_t i = 0; i < p_job.pipeline.constCount; i++) {
		RID buffer_rid = p_scratch.ubo_ring_buffer[p_scratch.ubo_ring_buffer_index];
		p_scratch.ubo_ring_buffer_index = (p_scratch.ubo_ring_buffer_index + 1) % FSR3_UBO_RING_BUFFER_SIZE;

		ERR_FAIL_NULL_V(p_job.cbs[i].data, FFX_ERROR_INVALID_ARGUMENT);
		RD::get_singleton()->buffer_update(buffer_rid, 0, p_job.cbs[i].num32BitEntries * sizeof(uint32_t), p_job.cbs[i].data);

		RD::Uniform buffer_uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, p_job.pipeline.constantBufferBindings[i].slotIndex, buffer_rid);
		compute_uniforms.push_back(buffer_uniform);
	}

	FSR3Effect::Device &device = *reinterpret_cast<FSR3Effect::Device *>(p_scratch.device);
	RD::Uniform u_point_clamp_sampler(RD::UniformType::UNIFORM_TYPE_SAMPLER, 0, device.point_clamp_sampler);
	RD::Uniform u_linear_clamp_sampler(RD::UniformType::UNIFORM_TYPE_SAMPLER, 1, device.linear_clamp_sampler);

	RD::ComputeListID compute_list = RD::get_singleton()->compute_list_begin();
	RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, backend_pipeline.pipeline_rid);
	RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set_cache->get_cache(root_signature.shader_rid, 0, u_point_clamp_sampler, u_linear_clamp_sampler), 0);
	RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set_cache->get_cache_vec(root_signature.shader_rid, 1, compute_uniforms), 1);
	RD::get_singleton()->compute_list_dispatch(compute_list, p_job.dimensions[0], p_job.dimensions[1], p_job.dimensions[2]);
	RD::get_singleton()->compute_list_end();

	return FFX_OK;
}

static FfxErrorCode execute_gpu_jobs_rd(FfxInterface *p_backend_interface, FfxCommandList p_command_list, FfxUInt32 p_effect_context_id) {
	ERR_FAIL_NULL_V(p_backend_interface, FFX_ERROR_INVALID_ARGUMENT);

	FSR3Context::Scratch &scratch = get_scratch(p_backend_interface);
	FfxErrorCode error_code = FFX_OK;
	for (const FfxGpuJobDescription &job : scratch.gpu_jobs) {
		switch (job.jobType) {
			case FFX_GPU_JOB_CLEAR_FLOAT: {
				error_code = execute_gpu_job_clear_float_rd(scratch, job.clearJobDescriptor);
			} break;
			case FFX_GPU_JOB_COPY: {
				error_code = execute_gpu_job_copy_rd(scratch, job.copyJobDescriptor);
			} break;
			case FFX_GPU_JOB_COMPUTE: {
				error_code = execute_gpu_job_compute_rd(scratch, job.computeJobDescriptor);
			} break;
			case FFX_GPU_JOB_BARRIER:
			case FFX_GPU_JOB_DISCARD: {
				// RD's graph places the barriers itself, and aliasing hints have no RD counterpart.
			} break;
			default: {
				error_code = FFX_ERROR_INVALID_ARGUMENT;
			} break;
		}

		if (error_code != FFX_OK) {
			scratch.gpu_jobs.clear();
			return error_code;
		}
	}

	scratch.gpu_jobs.clear();

	return FFX_OK;
}

static FfxResource get_resource_from_rid(RID *p_rid, const wchar_t *p_name) {
	FfxResource res = {};
	if (p_rid->is_null()) {
		return res;
	}

	wcscpy_s(res.name, p_name);

	RD::TextureFormat texture_format = RD::get_singleton()->texture_get_format(*p_rid);
	res.description.type = rd_texture_type_to_ffx_resource_type(texture_format.texture_type);
	res.description.format = rd_format_to_ffx_surface_format(texture_format.format);
	res.description.width = texture_format.width;
	res.description.height = texture_format.height;
	res.description.depth = texture_format.depth;
	res.description.mipCount = texture_format.mipmaps;
	res.description.flags = FFX_RESOURCE_FLAGS_NONE;
	res.description.usage = (texture_format.usage_bits & RD::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) ? FFX_RESOURCE_USAGE_DEPTHTARGET : FFX_RESOURCE_USAGE_READ_ONLY;
	if (texture_format.usage_bits & RD::TEXTURE_USAGE_STORAGE_BIT) {
		res.description.usage = FfxResourceUsage(res.description.usage | FFX_RESOURCE_USAGE_UAV);
	}
	res.resource = reinterpret_cast<void *>(p_rid);
	res.state = FFX_RESOURCE_STATE_COMPUTE_READ;

	return res;
}

static RID create_shared_texture(const FfxCreateResourceDescription &p_desc) {
	const FfxResourceDescription &res_desc = p_desc.resourceDescription;
	RD::TextureFormat texture_format;
	texture_format.texture_type = RD::TEXTURE_TYPE_2D;
	texture_format.format = ffx_surface_format_to_rd_format(res_desc.format);
	texture_format.usage_bits = ffx_usage_to_rd_usage_flags(res_desc.usage | FFX_RESOURCE_USAGE_UAV, texture_format.format);
	texture_format.width = res_desc.width;
	texture_format.height = res_desc.height;
	texture_format.depth = 1;
	texture_format.mipmaps = 1;
	texture_format.is_discardable = true;
	RID texture = RD::get_singleton()->texture_create(texture_format, RD::TextureView());
	ERR_FAIL_COND_V(texture.is_null(), RID());
	RD::get_singleton()->set_resource_name(texture, String(p_desc.name));
	return texture;
}

FSR3Context::~FSR3Context() {
	if (fsr_context_created) {
		ffxFsr3UpscalerContextDestroy(&fsr_context);
	}

	// A context whose creation failed half way leaves what the SDK had created (and the uniform buffers).
	RenderingDevice *rd = RD::get_singleton();
	for (uint32_t i = 0; i < scratch.resources.size(); i++) {
		if (scratch.resources.rids[i].is_valid() && scratch.resources.ids[i] != RESOURCE_ID_DYNAMIC) {
			for (const RID &slice : scratch.resources.mip_slice_rids[i]) {
				if (slice.is_valid()) {
					rd->free_rid(slice);
				}
			}
			rd->free_rid(scratch.resources.rids[i]);
		}
	}
	for (uint32_t i = 0; i < FSR3_UBO_RING_BUFFER_SIZE; i++) {
		if (scratch.ubo_ring_buffer[i].is_valid()) {
			rd->free_rid(scratch.ubo_ring_buffer[i]);
		}
	}
	RID *owned[] = { &dilated_depth, &dilated_motion_vectors, &reconstructed_previous_nearest_depth };
	for (RID *rid : owned) {
		if (rid->is_valid()) {
			RD::get_singleton()->free_rid(*rid);
		}
	}
}

FSR3Effect::FSR3Effect() {
	FfxDeviceCapabilities &capabilities = device.capabilities;
	capabilities = {};
	capabilities.maximumSupportedShaderModel = FFX_SHADER_MODEL_5_1;
	// Equal minimum and maximum: the SDK then keeps the reference Lanczos and never forces wave64.
	capabilities.waveLaneCountMin = 32;
	capabilities.waveLaneCountMax = 32;
	capabilities.fp16Supported = RD::get_singleton()->has_feature(RD::Features::SUPPORTS_HALF_FLOAT);
	capabilities.raytracingSupported = false;

	String general_defines =
			"\n#define FFX_GPU\n"
			"\n#define FFX_GLSL 1\n"
			"\n#define FFX_FSR3UPSCALER_OPTION_LOW_RESOLUTION_MOTION_VECTORS 1\n"
			"\n#define FFX_FSR3UPSCALER_OPTION_HDR_COLOR_INPUT 1\n"
			"\n#define FFX_FSR3UPSCALER_OPTION_INVERTED_DEPTH 1\n"
			"\n#define FFX_FSR3UPSCALER_OPTION_JITTERED_MOTION_VECTORS 0\n"
			"\n#define FFX_FSR3UPSCALER_OPTION_GODOT_REACTIVE_MASK_CLAMP 1\n"
			"\n#define FFX_FSR3UPSCALER_OPTION_GODOT_DERIVE_INVALID_MOTION_VECTORS 1\n";

	Vector<String> modes_single;
	modes_single.push_back("");

	Vector<String> modes_with_fp16;
	modes_with_fp16.push_back("");
	modes_with_fp16.push_back("\n#define FFX_HALF 1\n");

	const uint32_t fp16_variant = capabilities.fp16Supported ? 1 : 0;

	// Godot has no shader reflection that keeps binding names, so the bindings are listed by hand from the
	// FSR3UPSCALER_BIND_* defines of each GLSL pass (with low resolution motion vectors) and the names their
	// declarations use in fsr3upscaler/ffx_fsr3upscaler_callbacks_glsl.h. The SDK maps the names to its
	// resources (patchResourceBindings); keep these in sync when the library is updated.
	auto setup_pass = [&](FfxFsr3UpscalerPass p_pass, ShaderRD *p_shader, const Vector<String> &p_modes, uint32_t p_variant, Vector<FfxResourceBinding> p_sampled, Vector<FfxResourceBinding> p_storage, Vector<FfxResourceBinding> p_uniform) {
		Pass &pass = device.passes[p_pass];
		pass.shader = p_shader;
		pass.shader->initialize(p_modes, general_defines);
		pass.shader_version = pass.shader->version_create();
		pass.shader_variant = p_variant;
		pass.sampled_bindings = p_sampled;
		pass.storage_bindings = p_storage;
		pass.uniform_bindings = p_uniform;
	};

	setup_pass(FFX_FSR3UPSCALER_PASS_PREPARE_INPUTS, &shaders.prepare_inputs, modes_with_fp16, fp16_variant,
			{
					FfxResourceBinding{ 0, 0, 0, L"r_input_motion_vectors" },
					FfxResourceBinding{ 1, 0, 0, L"r_input_depth" },
					FfxResourceBinding{ 2, 0, 0, L"r_input_color_jittered" },
			},
			{
					FfxResourceBinding{ 3, 0, 0, L"rw_dilated_motion_vectors" },
					FfxResourceBinding{ 4, 0, 0, L"rw_dilated_depth" },
					FfxResourceBinding{ 5, 0, 0, L"rw_reconstructed_previous_nearest_depth" },
					FfxResourceBinding{ 6, 0, 0, L"rw_farthest_depth" },
					FfxResourceBinding{ 7, 0, 0, L"rw_current_luma" },
			},
			{
					FfxResourceBinding{ 8, 0, 0, L"cbFSR3Upscaler" },
			});

	setup_pass(FFX_FSR3UPSCALER_PASS_LUMA_PYRAMID, &shaders.luma_pyramid, modes_single, 0,
			{
					FfxResourceBinding{ 0, 0, 0, L"r_current_luma" },
					FfxResourceBinding{ 1, 0, 0, L"r_farthest_depth" },
			},
			{
					FfxResourceBinding{ 2, 0, 0, L"rw_spd_global_atomic" },
					FfxResourceBinding{ 3, 0, 0, L"rw_frame_info" },
					FfxResourceBinding{ 4, 0, 0, L"rw_spd_mip0" },
					FfxResourceBinding{ 5, 0, 0, L"rw_spd_mip1" },
					FfxResourceBinding{ 6, 0, 0, L"rw_spd_mip2" },
					FfxResourceBinding{ 7, 0, 0, L"rw_spd_mip3" },
					FfxResourceBinding{ 8, 0, 0, L"rw_spd_mip4" },
					FfxResourceBinding{ 9, 0, 0, L"rw_spd_mip5" },
					FfxResourceBinding{ 10, 0, 0, L"rw_farthest_depth_mip1" },
			},
			{
					FfxResourceBinding{ 11, 0, 0, L"cbFSR3Upscaler" },
					FfxResourceBinding{ 12, 0, 0, L"cbSPD" },
			});

	setup_pass(FFX_FSR3UPSCALER_PASS_SHADING_CHANGE_PYRAMID, &shaders.shading_change_pyramid, modes_single, 0,
			{
					FfxResourceBinding{ 0, 0, 0, L"r_current_luma" },
					FfxResourceBinding{ 1, 0, 0, L"r_previous_luma" },
					FfxResourceBinding{ 2, 0, 0, L"r_dilated_motion_vectors" },
					FfxResourceBinding{ 3, 0, 0, L"r_input_exposure" },
			},
			{
					FfxResourceBinding{ 4, 0, 0, L"rw_spd_global_atomic" },
					FfxResourceBinding{ 5, 0, 0, L"rw_spd_mip0" },
					FfxResourceBinding{ 6, 0, 0, L"rw_spd_mip1" },
					FfxResourceBinding{ 7, 0, 0, L"rw_spd_mip2" },
					FfxResourceBinding{ 8, 0, 0, L"rw_spd_mip3" },
					FfxResourceBinding{ 9, 0, 0, L"rw_spd_mip4" },
					FfxResourceBinding{ 10, 0, 0, L"rw_spd_mip5" },
			},
			{
					FfxResourceBinding{ 11, 0, 0, L"cbFSR3Upscaler" },
					FfxResourceBinding{ 12, 0, 0, L"cbSPD" },
			});

	setup_pass(FFX_FSR3UPSCALER_PASS_SHADING_CHANGE, &shaders.shading_change, modes_with_fp16, fp16_variant,
			{
					FfxResourceBinding{ 0, 0, 0, L"r_spd_mips" },
			},
			{
					FfxResourceBinding{ 1, 0, 0, L"rw_shading_change" },
			},
			{
					FfxResourceBinding{ 2, 0, 0, L"cbFSR3Upscaler" },
			});

	setup_pass(FFX_FSR3UPSCALER_PASS_PREPARE_REACTIVITY, &shaders.prepare_reactivity, modes_with_fp16, fp16_variant,
			{
					FfxResourceBinding{ 0, 0, 0, L"r_reconstructed_previous_nearest_depth" },
					FfxResourceBinding{ 1, 0, 0, L"r_dilated_motion_vectors" },
					FfxResourceBinding{ 2, 0, 0, L"r_dilated_depth" },
					FfxResourceBinding{ 3, 0, 0, L"r_reactive_mask" },
					FfxResourceBinding{ 4, 0, 0, L"r_transparency_and_composition_mask" },
					FfxResourceBinding{ 5, 0, 0, L"r_accumulation" },
					FfxResourceBinding{ 6, 0, 0, L"r_shading_change" },
					FfxResourceBinding{ 7, 0, 0, L"r_current_luma" },
					FfxResourceBinding{ 8, 0, 0, L"r_input_exposure" },
			},
			{
					FfxResourceBinding{ 9, 0, 0, L"rw_dilated_reactive_masks" },
					FfxResourceBinding{ 10, 0, 0, L"rw_new_locks" },
					FfxResourceBinding{ 11, 0, 0, L"rw_accumulation" },
			},
			{
					FfxResourceBinding{ 12, 0, 0, L"cbFSR3Upscaler" },
			});

	setup_pass(FFX_FSR3UPSCALER_PASS_LUMA_INSTABILITY, &shaders.luma_instability, modes_with_fp16, fp16_variant,
			{
					FfxResourceBinding{ 0, 0, 0, L"r_input_exposure" },
					FfxResourceBinding{ 1, 0, 0, L"r_dilated_reactive_masks" },
					FfxResourceBinding{ 2, 0, 0, L"r_dilated_motion_vectors" },
					FfxResourceBinding{ 3, 0, 0, L"r_frame_info" },
					FfxResourceBinding{ 4, 0, 0, L"r_luma_history" },
					FfxResourceBinding{ 5, 0, 0, L"r_farthest_depth_mip1" },
					FfxResourceBinding{ 6, 0, 0, L"r_current_luma" },
			},
			{
					FfxResourceBinding{ 7, 0, 0, L"rw_luma_history" },
					FfxResourceBinding{ 8, 0, 0, L"rw_luma_instability" },
			},
			{
					FfxResourceBinding{ 9, 0, 0, L"cbFSR3Upscaler" },
			});

	{
		// Accumulate: 4 variants (sharpening x FP16). Disable the FP16 path on NVIDIA as FSR2 does (reduced
		// occupancy and high VRAM throughput).
		Vector<String> accumulate_modes;
		accumulate_modes.push_back("\n");
		accumulate_modes.push_back("\n#define FFX_FSR3UPSCALER_OPTION_APPLY_SHARPENING 1\n");
		accumulate_modes.push_back("\n#define FFX_HALF 1\n");
		accumulate_modes.push_back("\n#define FFX_HALF 1\n#define FFX_FSR3UPSCALER_OPTION_APPLY_SHARPENING 1\n");

		const bool fp16_path_supported = RD::get_singleton()->get_device_vendor_name() != "NVIDIA";
		const uint32_t base_variant = capabilities.fp16Supported && fp16_path_supported ? 2 : 0;

		const Vector<FfxResourceBinding> sampled = {
			FfxResourceBinding{ 0, 0, 0, L"r_input_exposure" },
			FfxResourceBinding{ 1, 0, 0, L"r_dilated_reactive_masks" },
			FfxResourceBinding{ 2, 0, 0, L"r_dilated_motion_vectors" },
			FfxResourceBinding{ 3, 0, 0, L"r_internal_upscaled_color" },
			FfxResourceBinding{ 4, 0, 0, L"r_lanczos_lut" },
			FfxResourceBinding{ 5, 0, 0, L"r_farthest_depth_mip1" },
			FfxResourceBinding{ 6, 0, 0, L"r_current_luma" },
			FfxResourceBinding{ 7, 0, 0, L"r_luma_instability" },
			FfxResourceBinding{ 8, 0, 0, L"r_input_color_jittered" },
		};
		const Vector<FfxResourceBinding> storage = {
			FfxResourceBinding{ 9, 0, 0, L"rw_internal_upscaled_color" },
			FfxResourceBinding{ 10, 0, 0, L"rw_upscaled_output" },
			FfxResourceBinding{ 11, 0, 0, L"rw_new_locks" },
		};
		const Vector<FfxResourceBinding> uniform = {
			FfxResourceBinding{ 12, 0, 0, L"cbFSR3Upscaler" },
		};

		setup_pass(FFX_FSR3UPSCALER_PASS_ACCUMULATE, &shaders.accumulate, accumulate_modes, base_variant, sampled, storage, uniform);

		// The sharpening pass is the same shader in its sharpening variant.
		Pass &sharpen_pass = device.passes[FFX_FSR3UPSCALER_PASS_ACCUMULATE_SHARPEN];
		sharpen_pass = device.passes[FFX_FSR3UPSCALER_PASS_ACCUMULATE];
		sharpen_pass.shader_variant = base_variant + 1;
		sharpen_pass.pipeline = Pipeline();
		sharpen_pass.root_signature = RootSignature();
	}

	setup_pass(FFX_FSR3UPSCALER_PASS_RCAS, &shaders.rcas, modes_single, 0,
			{
					FfxResourceBinding{ 0, 0, 0, L"r_input_exposure" },
					FfxResourceBinding{ 1, 0, 0, L"r_rcas_input" },
			},
			{
					FfxResourceBinding{ 2, 0, 0, L"rw_upscaled_output" },
			},
			{
					FfxResourceBinding{ 3, 0, 0, L"cbFSR3Upscaler" },
					FfxResourceBinding{ 4, 0, 0, L"cbRCAS" },
			});

	setup_pass(FFX_FSR3UPSCALER_PASS_DEBUG_VIEW, &shaders.debug_view, modes_single, 0,
			{
					FfxResourceBinding{ 0, 0, 0, L"r_dilated_reactive_masks" },
					FfxResourceBinding{ 1, 0, 0, L"r_dilated_motion_vectors" },
					FfxResourceBinding{ 2, 0, 0, L"r_dilated_depth" },
					FfxResourceBinding{ 3, 0, 0, L"r_internal_upscaled_color" },
					FfxResourceBinding{ 4, 0, 0, L"r_input_exposure" },
			},
			{
					FfxResourceBinding{ 5, 0, 0, L"rw_upscaled_output" },
			},
			{
					FfxResourceBinding{ 6, 0, 0, L"cbFSR3Upscaler" },
			});

	setup_pass(FFX_FSR3UPSCALER_PASS_GENERATE_REACTIVE, &shaders.autogen_reactive, modes_with_fp16, fp16_variant,
			{
					FfxResourceBinding{ 0, 0, 0, L"r_input_opaque_only" },
					FfxResourceBinding{ 1, 0, 0, L"r_input_color_jittered" },
			},
			{
					FfxResourceBinding{ 2, 0, 0, L"rw_output_autoreactive" },
					// rw_output_autocomposition (3) is declared but has no SDK resource; this pass is never dispatched.
			},
			{
					FfxResourceBinding{ 4, 0, 0, L"cbFSR3Upscaler" },
					FfxResourceBinding{ 5, 0, 0, L"cbGenerateReactive" },
			});

	// FFX_FSR3UPSCALER_PASS_TCR_AUTOGENERATE is no longer supported by the SDK and never requested.

	RD::SamplerState state;
	state.mag_filter = RD::SAMPLER_FILTER_NEAREST;
	state.min_filter = RD::SAMPLER_FILTER_NEAREST;
	state.repeat_u = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
	state.repeat_v = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
	state.repeat_w = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
	state.min_lod = -1000.0f;
	state.max_lod = 1000.0f;
	state.anisotropy_max = 1.0;
	device.point_clamp_sampler = RD::get_singleton()->sampler_create(state);
	ERR_FAIL_COND(device.point_clamp_sampler.is_null());

	state.mag_filter = RD::SAMPLER_FILTER_LINEAR;
	state.min_filter = RD::SAMPLER_FILTER_LINEAR;
	device.linear_clamp_sampler = RD::get_singleton()->sampler_create(state);
	ERR_FAIL_COND(device.linear_clamp_sampler.is_null());
}

FSR3Effect::~FSR3Effect() {
	RD::get_singleton()->free_rid(device.point_clamp_sampler);
	RD::get_singleton()->free_rid(device.linear_clamp_sampler);

	// Freeing a shader frees the pipelines made from it. The sharpening pass shares the accumulate pass's version.
	for (uint32_t i = 0; i < FFX_FSR3UPSCALER_PASS_COUNT; i++) {
		Pass &pass = device.passes[i];
		if (pass.shader != nullptr && i != FFX_FSR3UPSCALER_PASS_ACCUMULATE_SHARPEN) {
			pass.shader->version_free(pass.shader_version);
		}
	}
}

FSR3Context *FSR3Effect::create_context(Size2i p_internal_size, Size2i p_target_size) {
	FSR3Context *context = memnew(RendererRD::FSR3Context);
	context->fsr_desc.flags = FSR3_CONTEXT_FLAGS;
	context->fsr_desc.maxRenderSize.width = p_internal_size.x;
	context->fsr_desc.maxRenderSize.height = p_internal_size.y;
	context->fsr_desc.maxUpscaleSize.width = p_target_size.x;
	context->fsr_desc.maxUpscaleSize.height = p_target_size.y;
	context->fsr_desc.fpMessage = nullptr;

	FfxInterface &functions = context->fsr_desc.backendInterface;
	functions = {};
	functions.fpGetSDKVersion = get_sdk_version_rd;
	functions.fpGetEffectGpuMemoryUsage = get_effect_gpu_memory_usage_rd;
	functions.fpCreateBackendContext = create_backend_context_rd;
	functions.fpGetDeviceCapabilities = get_device_capabilities_rd;
	functions.fpDestroyBackendContext = destroy_backend_context_rd;
	functions.fpCreateResource = create_resource_rd;
	functions.fpRegisterResource = register_resource_rd;
	functions.fpGetResource = get_resource_rd;
	functions.fpUnregisterResources = unregister_resources_rd;
	functions.fpRegisterStaticResource = register_static_resource_rd;
	functions.fpGetResourceDescription = get_resource_description_rd;
	functions.fpDestroyResource = destroy_resource_rd;
	functions.fpStageConstantBufferDataFunc = stage_constant_buffer_data_rd;
	functions.fpCreatePipeline = create_pipeline_rd;
	functions.fpDestroyPipeline = destroy_pipeline_rd;
	functions.fpScheduleGpuJob = schedule_gpu_job_rd;
	functions.fpExecuteGpuJobs = execute_gpu_jobs_rd;
	functions.scratchBuffer = &context->scratch;
	functions.scratchBufferSize = sizeof(context->scratch);
	functions.device = &device;

	FfxErrorCode result = ffxFsr3UpscalerContextCreate(&context->fsr_context, &context->fsr_desc);
	if (result != FFX_OK) {
		ERR_PRINT(vformat("FSR3: could not create the upscaler context (FfxErrorCode %d).", int(result)));
		memdelete(context);
		return nullptr;
	}
	context->fsr_context_created = true;

	// FSR 3.1 leaves these to the application (frame generation reads them too).
	FfxFsr3UpscalerSharedResourceDescriptions shared = {};
	result = ffxFsr3UpscalerGetSharedResourceDescriptions(&context->fsr_context, &shared);
	if (result != FFX_OK) {
		memdelete(context);
		ERR_FAIL_V_MSG(nullptr, "FSR3: no shared resource descriptions.");
	}
	context->dilated_depth = create_shared_texture(shared.dilatedDepth);
	context->dilated_motion_vectors = create_shared_texture(shared.dilatedMotionVectors);
	context->reconstructed_previous_nearest_depth = create_shared_texture(shared.reconstructedPrevNearestDepth);
	if (context->dilated_depth.is_null() || context->dilated_motion_vectors.is_null() || context->reconstructed_previous_nearest_depth.is_null()) {
		memdelete(context);
		return nullptr;
	}

	return context;
}

void FSR3Effect::upscale(const Parameters &p_params) {
	FSR3Context *context = p_params.context;
	ERR_FAIL_NULL(context);

	FfxFsr3UpscalerDispatchDescription dispatch_desc = {};
	RID color = p_params.color;
	RID depth = p_params.depth;
	RID velocity = p_params.velocity;
	RID reactive = p_params.reactive;
	RID exposure = p_params.exposure;
	RID output = p_params.output;
	dispatch_desc.commandList = nullptr;
	dispatch_desc.color = get_resource_from_rid(&color, L"color");
	dispatch_desc.depth = get_resource_from_rid(&depth, L"depth");
	dispatch_desc.motionVectors = get_resource_from_rid(&velocity, L"velocity");
	dispatch_desc.reactive = get_resource_from_rid(&reactive, L"reactive");
	dispatch_desc.exposure = get_resource_from_rid(&exposure, L"exposure");
	dispatch_desc.transparencyAndComposition = {};
	dispatch_desc.dilatedDepth = get_resource_from_rid(&context->dilated_depth, L"dilated_depth");
	dispatch_desc.dilatedMotionVectors = get_resource_from_rid(&context->dilated_motion_vectors, L"dilated_motion_vectors");
	dispatch_desc.reconstructedPrevNearestDepth = get_resource_from_rid(&context->reconstructed_previous_nearest_depth, L"reconstructed_previous_nearest_depth");
	dispatch_desc.output = get_resource_from_rid(&output, L"output");
	dispatch_desc.jitterOffset.x = p_params.jitter.x;
	dispatch_desc.jitterOffset.y = p_params.jitter.y;
	dispatch_desc.motionVectorScale.x = float(p_params.internal_size.width);
	dispatch_desc.motionVectorScale.y = float(p_params.internal_size.height);
	dispatch_desc.reset = p_params.reset_accumulation;
	dispatch_desc.renderSize.width = p_params.internal_size.width;
	dispatch_desc.renderSize.height = p_params.internal_size.height;
	dispatch_desc.upscaleSize = context->fsr_desc.maxUpscaleSize;
	dispatch_desc.enableSharpening = (p_params.sharpness > 1e-6f);
	dispatch_desc.sharpness = p_params.sharpness;
	// Milliseconds, as for FSR2.
	dispatch_desc.frameTimeDelta = p_params.delta_time;
	dispatch_desc.preExposure = 1.0f;
	dispatch_desc.cameraNear = p_params.z_near;
	dispatch_desc.cameraFar = p_params.z_far;
	dispatch_desc.cameraFovAngleVertical = p_params.fovy;
	dispatch_desc.viewSpaceToMetersFactor = 1.0f;
	dispatch_desc.flags = 0;

	RendererRD::MaterialStorage::store_camera(p_params.reprojection, dispatch_desc.reprojectionMatrix);

	FfxErrorCode result = ffxFsr3UpscalerContextDispatch(&context->fsr_context, &dispatch_desc);
	ERR_FAIL_COND_MSG(result != FFX_OK, vformat("FSR3: dispatch failed (FfxErrorCode %d).", int(result)));
}
