#include "zircon_render_graph_pass_model_static.h"

#include <kotek.core.main_manager/include/kotek_core_main_manager.h>

#include "../../../../ecs/zircon_factory.h"
#include "../../../../game/session/zircon_session_game.h"
#include "../../../../game/session/zircon_session_game_manager.h"
#include "../../../../world/zircon_world.h"
// task Z24 B5b: the binning classification's frustum planes extract
// through the chunk pool's shared static (never forked)
#include "zircon_render_chunk_pool.h"

#include <cmath>
#include <cstring>

namespace
{
	// the fallback cube fixture data: 6 faces x 4 vertices, unit cube
	// centered at the origin (AABB [-1,-1,-1] .. [1,1,1]), per-face
	// normal + ABGR color so faces read apart in the unlit pass
	constexpr zircon_model_static_vertex_t
		_kCubeVertices
			[no_streaming::zircon_render_graph_pass_model_static_bgfx::
					kCubeVertexCount] = {
				// +X (red)
				{{1.0f, -1.0f, -1.0f}, {1.0f, 0.0f, 0.0f}, 0xff0000ff},
				{{1.0f, 1.0f, -1.0f}, {1.0f, 0.0f, 0.0f}, 0xff0000ff},
				{{1.0f, 1.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0xff0000ff},
				{{1.0f, -1.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0xff0000ff},
				// -X (dark red)
				{{-1.0f, -1.0f, 1.0f}, {-1.0f, 0.0f, 0.0f}, 0xff0000aa},
				{{-1.0f, 1.0f, 1.0f}, {-1.0f, 0.0f, 0.0f}, 0xff0000aa},
				{{-1.0f, 1.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, 0xff0000aa},
				{{-1.0f, -1.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, 0xff0000aa},
				// +Y (green)
				{{-1.0f, 1.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, 0xff00ff00},
				{{-1.0f, 1.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, 0xff00ff00},
				{{1.0f, 1.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, 0xff00ff00},
				{{1.0f, 1.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, 0xff00ff00},
				// -Y (dark green)
				{{-1.0f, -1.0f, -1.0f}, {0.0f, -1.0f, 0.0f}, 0xff00aa00},
				{{-1.0f, -1.0f, 1.0f}, {0.0f, -1.0f, 0.0f}, 0xff00aa00},
				{{1.0f, -1.0f, 1.0f}, {0.0f, -1.0f, 0.0f}, 0xff00aa00},
				{{1.0f, -1.0f, 1.0f}, {0.0f, -1.0f, 0.0f}, 0xff00aa00},
				// +Z (blue)
				{{-1.0f, -1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, 0xffff0000},
				{{1.0f, -1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, 0xffff0000},
				{{1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, 0xffff0000},
				{{-1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, 0xffff0000},
				// -Z (dark blue)
				{{1.0f, -1.0f, -1.0f}, {0.0f, 0.0f, -1.0f}, 0xffaa0000},
				{{-1.0f, -1.0f, -1.0f}, {0.0f, 0.0f, -1.0f}, 0xffaa0000},
				{{-1.0f, 1.0f, -1.0f}, {0.0f, 0.0f, -1.0f}, 0xffaa0000},
				{{1.0f, 1.0f, -1.0f}, {0.0f, 0.0f, -1.0f}, 0xffaa0000},
		};

	// the upload staging (the file scratch buffer) holds the converted
	// vertex array followed by the 16-bit index array — prove it fits
	// for the loader's maximum output
	static_assert(
		zircon_DEF_GLTF_MAX_VERTEX_COUNT *
					sizeof(zircon_model_static_vertex_t) +
				zircon_DEF_GLTF_MAX_INDEX_COUNT *
					sizeof(KUN_KOTEK uint16_t) <=
			zircon_DEF_RENDER_PASS_MODEL_STATIC_MESH_FILE_MAX_SIZE,
		"the mesh file scratch must hold the converted upload staging");
	// the index upload is 16-bit, so the vertex cap must fit it
	static_assert(zircon_DEF_GLTF_MAX_VERTEX_COUNT <= 65536,
		"16-bit indices can't address more vertices");
} // namespace

namespace no_streaming
{
	zircon_render_graph_pass_model_static_bgfx::
		zircon_render_graph_pass_model_static_bgfx(void) :
		zircon_render_graph_pass_bgfx(),
		m_vertex_buffer{BGFX_INVALID_HANDLE},
		m_index_buffer{BGFX_INVALID_HANDLE},
		m_program{BGFX_INVALID_HANDLE},
		m_uniform_light_dir{BGFX_INVALID_HANDLE},
		m_uniform_light_color{BGFX_INVALID_HANDLE},
		m_uniform_ambient{BGFX_INVALID_HANDLE},
		m_uniform_camera_pos{BGFX_INVALID_HANDLE},
		m_uniform_shadow_cascade_view_proj{BGFX_INVALID_HANDLE},
		m_uniform_shadow_split_far{BGFX_INVALID_HANDLE},
		m_uniform_shadow_meta{BGFX_INVALID_HANDLE},
		m_uniform_shadow_map{BGFX_INVALID_HANDLE},
		m_shadow_dummy_texture{BGFX_INVALID_HANDLE},
		m_is_warned_about_missing_program{false},
		m_is_warned_about_mesh_cache_full{false},
		m_last_submitted_draw_count{0xffffffffu}
	{
		for (auto& slot : this->m_mesh_slots)
		{
			slot.m_vertex_buffer = BGFX_INVALID_HANDLE;
			slot.m_index_buffer = BGFX_INVALID_HANDLE;
			slot.m_is_failed = false;
		}
	}

	zircon_render_graph_pass_model_static_bgfx::
		~zircon_render_graph_pass_model_static_bgfx(void)
	{
	}

	void zircon_render_graph_pass_model_static_bgfx::OnCreateResources(
		KUN_KOTEK KUN_CORE ktkMainManager* p_manager_main,
		KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_manager_resource)
	{
		KOTEK_ASSERT(p_manager_main, "must be valid!");

		this->m_p_manager_main = p_manager_main;
		this->m_p_manager_resource = p_manager_resource;

		this->m_layout.begin()
			.add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
			.add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
			.add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
			.end();

		zircon_model_static_vertex_t vertices[kCubeVertexCount];
		KUN_KOTEK uint16_t indices[kCubeIndexCount];

		build_cube_mesh(vertices, indices);

		this->m_vertex_buffer = bgfx::createVertexBuffer(
			bgfx::copy(vertices, sizeof(vertices)), this->m_layout);
		this->m_index_buffer = bgfx::createIndexBuffer(
			bgfx::copy(indices, sizeof(indices)));

		KOTEK_ASSERT(bgfx::isValid(this->m_vertex_buffer),
			"failed to create the fallback cube vertex buffer!");
		KOTEK_ASSERT(bgfx::isValid(this->m_index_buffer),
			"failed to create the fallback cube index buffer!");

		// the LightParams cbuffer members of the fragment stage (the
		// names mirror the shader's cbuffer and the cmake uniform table);
		// all four are pass-written — none is a bgfx predefined uniform
		this->m_uniform_light_dir =
			bgfx::createUniform("u_lightDir", bgfx::UniformType::Vec4);
		this->m_uniform_light_color =
			bgfx::createUniform("u_lightColor", bgfx::UniformType::Vec4);
		this->m_uniform_ambient =
			bgfx::createUniform("u_ambient", bgfx::UniformType::Vec4);
		this->m_uniform_camera_pos =
			bgfx::createUniform("u_cameraPos", bgfx::UniformType::Vec4);

		KOTEK_ASSERT(bgfx::isValid(this->m_uniform_light_dir) &&
				bgfx::isValid(this->m_uniform_light_color) &&
				bgfx::isValid(this->m_uniform_ambient) &&
				bgfx::isValid(this->m_uniform_camera_pos),
			"failed to create the model_static light uniforms!");

		// the blob names the shader pipeline (Slang, see AGENTS.md §5a)
		// produces from data_game/shaders/slang/model_static.<stage>.slang;
		// until they exist the pass stays inert (one-time warning)
		bgfx::ShaderHandle shader_vertex =
			this->load_shader_blob("model_static.vs.bin");
		bgfx::ShaderHandle shader_fragment =
			this->load_shader_blob("model_static.fs.bin");

		if (bgfx::isValid(shader_vertex) && bgfx::isValid(shader_fragment))
		{
			this->m_program = bgfx::createProgram(
				shader_vertex, shader_fragment, true);

			KOTEK_ASSERT(bgfx::isValid(this->m_program),
				"failed to link the model_static program!");
		}
		else
		{
			if (bgfx::isValid(shader_vertex))
				bgfx::destroy(shader_vertex);
			if (bgfx::isValid(shader_fragment))
				bgfx::destroy(shader_fragment);

			if (this->m_is_warned_about_missing_program == false)
			{
				KOTEK_MESSAGE_WARNING(
					"[model_static] compiled shader blobs are absent "
					"under data_user/shader_cache/bgfx/ (the Slang "
					"pipeline has not produced them yet) — the pass "
					"stays inert");

				this->m_is_warned_about_missing_program = true;
			}
		}

		// task Z24 B5b: the light cluster rig (buffers + uniforms are
		// created unconditionally; the binning program is optional — a
		// shader cache predating the pipeline keeps the rig binning-inert
		// and the frames fall back to the directional)
		this->m_light_rig.create("[model_static]");

		{
			bgfx::ShaderHandle shader_light_bin =
				this->load_shader_blob("light_cluster_bin.cs.bin");

			if (bgfx::isValid(shader_light_bin))
			{
				bgfx::ProgramHandle program_bin =
					bgfx::createProgram(shader_light_bin, true);

				if (bgfx::isValid(program_bin))
				{
					this->m_light_rig.set_binning_program(program_bin);
				}
				else
				{
					KOTEK_MESSAGE_WARNING(
						"[model_static] the light binning program failed "
						"to link — the clustered path stays inactive");
				}
			}
		}

		// task Z24 B5c: the inert CSM contract (see the header's member
		// comment — no shadow maps on this CPU path; the FS's declared
		// uniforms are all created, the meta is zeroed per drawn frame,
		// and the stage-6 dummy is a 1x1 Texture2DArray of
		// ZIRCON_DEF_SHADOW_CASCADE_COUNT R32F layers at the fully-lit
		// depth 1.0)
		this->m_uniform_shadow_cascade_view_proj = bgfx::createUniform(
			"u_shadowCascadeViewProj", bgfx::UniformType::Mat4,
			ZIRCON_DEF_SHADOW_CASCADE_COUNT);
		this->m_uniform_shadow_split_far =
			bgfx::createUniform("u_shadowSplitFar", bgfx::UniformType::Vec4);
		this->m_uniform_shadow_meta =
			bgfx::createUniform("u_shadowMeta", bgfx::UniformType::Vec4);
		this->m_uniform_shadow_map =
			bgfx::createUniform("u_shadowMap", bgfx::UniformType::Sampler);

		{
			const float lit_depth[4] = {1.0f, 1.0f, 1.0f, 1.0f};

			this->m_shadow_dummy_texture = bgfx::createTexture2D(1, 1,
				false, ZIRCON_DEF_SHADOW_CASCADE_COUNT,
				bgfx::TextureFormat::R32F, BGFX_TEXTURE_NONE,
				bgfx::copy(lit_depth, sizeof(lit_depth)));
		}

		KOTEK_ASSERT(
			bgfx::isValid(this->m_uniform_shadow_cascade_view_proj) &&
				bgfx::isValid(this->m_uniform_shadow_split_far) &&
				bgfx::isValid(this->m_uniform_shadow_meta) &&
				bgfx::isValid(this->m_uniform_shadow_map) &&
				bgfx::isValid(this->m_shadow_dummy_texture),
			"failed to create the model_static inert shadow contract!");
	}

	void zircon_render_graph_pass_model_static_bgfx::OnDestroyResources()
	{
		this->m_light_rig.destroy();

		if (bgfx::isValid(this->m_program))
		{
			bgfx::destroy(this->m_program);
			this->m_program = BGFX_INVALID_HANDLE;
		}

		// task Z24 B5c: the inert shadow contract's handles
		if (bgfx::isValid(this->m_shadow_dummy_texture))
		{
			bgfx::destroy(this->m_shadow_dummy_texture);
			this->m_shadow_dummy_texture = BGFX_INVALID_HANDLE;
		}

		bgfx::UniformHandle* p_uniforms[] = {&this->m_uniform_light_dir,
			&this->m_uniform_light_color, &this->m_uniform_ambient,
			&this->m_uniform_camera_pos,
			&this->m_uniform_shadow_cascade_view_proj,
			&this->m_uniform_shadow_split_far, &this->m_uniform_shadow_meta,
			&this->m_uniform_shadow_map};

		for (bgfx::UniformHandle* p_uniform : p_uniforms)
		{
			if (bgfx::isValid(*p_uniform))
			{
				bgfx::destroy(*p_uniform);
				*p_uniform = BGFX_INVALID_HANDLE;
			}
		}

		if (bgfx::isValid(this->m_index_buffer))
		{
			bgfx::destroy(this->m_index_buffer);
			this->m_index_buffer = BGFX_INVALID_HANDLE;
		}

		if (bgfx::isValid(this->m_vertex_buffer))
		{
			bgfx::destroy(this->m_vertex_buffer);
			this->m_vertex_buffer = BGFX_INVALID_HANDLE;
		}

		for (auto& slot : this->m_mesh_slots)
		{
			if (bgfx::isValid(slot.m_index_buffer))
			{
				bgfx::destroy(slot.m_index_buffer);
				slot.m_index_buffer = BGFX_INVALID_HANDLE;
			}

			if (bgfx::isValid(slot.m_vertex_buffer))
			{
				bgfx::destroy(slot.m_vertex_buffer);
				slot.m_vertex_buffer = BGFX_INVALID_HANDLE;
			}

			slot.m_name.clear();
			slot.m_submeshes.clear();
			slot.m_is_failed = false;
		}

		this->m_last_submitted_draw_count = 0xffffffffu;
	}

	void zircon_render_graph_pass_model_static_bgfx::OnUpdate(
		const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass,
		KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
	{
	}

	void zircon_render_graph_pass_model_static_bgfx::OnRender(
		const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass,
		KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
	{
		KUN_KOTEK uint32_t submitted_draw_count = 0;

		if (bgfx::isValid(this->m_program))
		{
			zircon_session_game* p_session = nullptr;

			if (this->m_p_manager_session_game)
			{
				// scan the (single-slot) session pool directly:
				// get_current_session_id is only driven through the
				// console-command path and get_session asserts on an
				// unknown id, so probing the current id first is not
				// safe; the game graph only ever draws while its
				// session exists
				for (KUN_KOTEK uint8_t session_id = 0;
					 session_id <
					 ZIRCON_DEF_SESSION_GAME_MANAGER_MAX_SESSION_COUNT;
					 ++session_id)
				{
					p_session =
						this->m_p_manager_session_game->get_session(
							session_id);

					if (p_session)
						break;
				}
			}

			zircon_world* p_world =
				p_session ? p_session->get_world() : nullptr;

			if (p_world && p_world->is_initialized())
			{
				zircon_factory* p_factory = p_world->get_factory();
				zircon_ecs_context_t* p_context =
					p_world->get_ecs_context();

				if (p_factory && p_context)
				{
					const KUN_KOTEK uint32_t draw_item_count =
						collect_draw_items(p_factory, p_context,
							p_world->get_entity_count_max_limit(),
							this->m_draw_items,
							zircon_DEF_RENDER_PASS_MODEL_STATIC_MAX_DRAW_COUNT);

					if (draw_item_count)
					{
						bgfx::ViewId pass_id =
							static_cast<bgfx::ViewId>(my_id_in_queue);

						// the present pass (earlier slot) clears the
						// color; this pass owns the depth clear and the
						// 3D draws
						bgfx::setViewRect(pass_id, 0, 0,
							bgfx::BackbufferRatio::Equal);
						bgfx::setViewClear(pass_id, BGFX_CLEAR_DEPTH);

						float view[16];
						float projection[16];
						bool is_camera_driven = false;

						// view/projection from the first enabled camera
						// component when one exists
						KUN_KOTEK entity_t entity_ids
							[zircon_DEF_RENDER_PASS_MODEL_STATIC_MAX_DRAW_COUNT];

						KUN_KOTEK uint32_t entity_count =
							p_factory->get_all_entities(p_context,
								p_world->get_entity_count_max_limit(),
								entity_ids,
								zircon_DEF_RENDER_PASS_MODEL_STATIC_MAX_DRAW_COUNT);

						for (KUN_KOTEK uint32_t entity_index = 0;
							 entity_index < entity_count; ++entity_index)
						{
							if (p_factory->has_component(p_context,
									entity_ids[entity_index],
									eZirconComponentType::
										kzircon_component_camera) ==
								false)
							{
								continue;
							}

							zircon_component_camera* p_camera =
								static_cast<zircon_component_camera*>(
									p_factory->get_component_by_enum(
										p_context,
										entity_ids[entity_index],
										eZirconComponentType::
											kzircon_component_camera));

							if (p_camera == nullptr ||
								p_camera->is_enabled() == false)
							{
								continue;
							}

							const float* p_view = KUN_KOTEK KUN_MATH value_ptr(
								p_camera->get_view());
							const float* p_projection =
								KUN_KOTEK KUN_MATH value_ptr(
									p_camera->get_projection());

							for (int element_index = 0; element_index < 16;
								 ++element_index)
							{
								view[element_index] =
									p_view[element_index];
								projection[element_index] =
									p_projection[element_index];
							}

							is_camera_driven = true;
							break;
						}

						if (is_camera_driven == false)
						{
							// sane default: look at the origin from an
							// elevated diagonal, 60-degree fov
							bx::mtxLookAt(view, bx::Vec3(4.0f, 3.0f, 4.0f),
								bx::Vec3(0.0f, 0.0f, 0.0f),
								bx::Vec3(0.0f, 1.0f, 0.0f));

							float aspect_ratio = 4.0f / 3.0f;

							if (this->m_p_manager_main &&
								this->m_p_manager_main
									->Get_WindowManager())
							{
								int window_width =
									this->m_p_manager_main
										->Get_WindowManager()
										->ActiveWindow_GetWidth();
								int window_height =
									this->m_p_manager_main
										->Get_WindowManager()
										->ActiveWindow_GetHeight();

								if (window_width > 0 && window_height > 0)
								{
									aspect_ratio =
										static_cast<float>(window_width) /
										static_cast<float>(window_height);
								}
							}

							bx::mtxProj(projection, 60.0f, aspect_ratio,
								0.1f, 100.0f,
								bgfx::getCaps()->homogeneousDepth);
						}

						bgfx::setViewTransform(pass_id, view, projection);

						// ---- task Z24 B5b: the per-frame light collection
						// ---- + the clustered binning drive. Zero collected
						// ---- lights keeps the clustered branch off (the
						// ---- fallback directional answers — the pre-B5b
						// ---- behavior, never regressed)
						{
							this->m_light_buffer.collect_from_world(p_factory,
								p_context,
								p_world->get_entity_count_max_limit());

							// the binning classification's inputs: the same
							// view-projection the draw uses + its frustum
							// planes (the chunk pool's shared static)
							float light_view_projection[16];

							bx::mtxMul(light_view_projection, view,
								projection);

							float light_planes[24];

							zircon_render_chunk_pool::extract_frustum_planes(
								light_view_projection, light_planes);

							KUN_KOTEK uint32_t screen_width = 0;
							KUN_KOTEK uint32_t screen_height = 0;

							if (this->m_p_manager_main &&
								this->m_p_manager_main->Get_WindowManager())
							{
								const int window_width =
									this->m_p_manager_main
										->Get_WindowManager()
										->ActiveWindow_GetWidth();
								const int window_height =
									this->m_p_manager_main
										->Get_WindowManager()
										->ActiveWindow_GetHeight();

								if (window_width > 0 && window_height > 0)
								{
									screen_width = static_cast<KUN_KOTEK uint32_t>(
										window_width);
									screen_height =
										static_cast<KUN_KOTEK uint32_t>(
											window_height);
								}
							}

							this->m_light_rig.drive(pass_id,
								this->m_light_buffer, light_planes,
								light_view_projection, screen_width,
								screen_height);

							// the binning dispatches must reach the GPU
							// before the draws that read their lists —
							// submission order, never sort-reordered (only
							// when the clustered path runs: the fallback
							// frame keeps the pre-B5b view configuration
							// byte-identical)
							if (this->m_light_rig.is_clustered_active())
							{
								bgfx::setViewMode(
									pass_id, bgfx::ViewMode::Sequential);
							}
						}

						// the fixed scene light (P2g — the FALLBACK
						// contract since task Z24 B5b: it answers when
						// the frame collected zero enabled light
						// components) + the
						// per-frame camera position for the specular
						// view vector; uniforms are bgfx frame state
						// captured at submit, so one fill covers every
						// draw below
						float light_dir[4] = {
							zircon_DEF_RENDER_PASS_MODEL_STATIC_LIGHT_DIR_FROM_X,
							zircon_DEF_RENDER_PASS_MODEL_STATIC_LIGHT_DIR_FROM_Y,
							zircon_DEF_RENDER_PASS_MODEL_STATIC_LIGHT_DIR_FROM_Z,
							0.0f};

						const float light_dir_length = KUN_KOTEK KUN_KTK sqrt(
							light_dir[0] * light_dir[0] +
							light_dir[1] * light_dir[1] +
							light_dir[2] * light_dir[2]);

						KOTEK_ASSERT(light_dir_length > 0.0f,
							"the model_static light direction degenerated");

						if (light_dir_length > 0.0f)
						{
							light_dir[0] /= light_dir_length;
							light_dir[1] /= light_dir_length;
							light_dir[2] /= light_dir_length;
						}

						const float light_color[4] = {
							zircon_DEF_RENDER_PASS_MODEL_STATIC_LIGHT_COLOR_R,
							zircon_DEF_RENDER_PASS_MODEL_STATIC_LIGHT_COLOR_G,
							zircon_DEF_RENDER_PASS_MODEL_STATIC_LIGHT_COLOR_B,
							1.0f};
						const float ambient[4] = {
							zircon_DEF_RENDER_PASS_MODEL_STATIC_AMBIENT_R,
							zircon_DEF_RENDER_PASS_MODEL_STATIC_AMBIENT_G,
							zircon_DEF_RENDER_PASS_MODEL_STATIC_AMBIENT_B,
							1.0f};

						float camera_position[3];
						compute_camera_position(view, camera_position);

						const float camera_pos[4] = {camera_position[0],
							camera_position[1], camera_position[2], 1.0f};

						bgfx::setUniform(
							this->m_uniform_light_dir, light_dir);
						bgfx::setUniform(
							this->m_uniform_light_color, light_color);
						bgfx::setUniform(this->m_uniform_ambient, ambient);
						bgfx::setUniform(
							this->m_uniform_camera_pos, camera_pos);

						// task Z24 B5c: the inert shadow contract — the
						// meta zeroed EVERY drawn frame (the FS's factor
						// branch key is never stale; this CPU path carries
						// no shadow maps — see the header)
						const float shadow_meta_off[4] = {0.0f, 0.0f, 0.0f,
							0.0f};

						bgfx::setUniform(this->m_uniform_shadow_meta,
							shadow_meta_off);

						for (KUN_KOTEK uint32_t draw_index = 0;
							 draw_index < draw_item_count; ++draw_index)
						{
							const zircon_render_pass_model_static_draw_item_t&
								item = this->m_draw_items[draw_index];

							// task Z24 B5b: the fragment stage's light
							// table + tile lists — RE-BOUND per draw: the
							// submit's BGFX_DISCARD_ALL drops the binding
							// table after every item (the always-bound
							// rule keeps the d3d11 SRV validation quiet in
							// the fallback mode too)
							this->m_light_rig.bind_for_draw(pass_id);

							// task Z24 B5c: the stage-6 dummy (the same
							// always-bound rule — the factor-1.0 branch
							// never samples it)
							bgfx::setTexture(
								ZIRCON_DEF_SHADOW_FS_TEXTURE_STAGE,
								this->m_uniform_shadow_map,
								this->m_shadow_dummy_texture);

							// no culling: the fallback cube reads
							// double-sided, the pass does not care
							// about winding yet
							constexpr KUN_KOTEK uint64_t _kState =
								BGFX_STATE_WRITE_RGB |
								BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z |
								BGFX_STATE_DEPTH_TEST_LESS;

							if (item.m_mesh_name.empty())
							{
								bgfx::setTransform(item.m_model_matrix);

								bgfx::setVertexBuffer(
									0, this->m_vertex_buffer);
								bgfx::setIndexBuffer(this->m_index_buffer);

								bgfx::setState(_kState);

								bgfx::submit(pass_id, this->m_program);
								++submitted_draw_count;
							}
							else
							{
								const zircon_render_pass_model_static_mesh_slot_t*
									p_slot = this->resolve_mesh(
										item.m_mesh_name.c_str());

								if (p_slot == nullptr ||
									bgfx::isValid(
										p_slot->m_vertex_buffer) == false)
								{
									continue;
								}

								for (const auto& submesh :
									p_slot->m_submeshes)
								{
									// the node's flattened world
									// transform applies first, then the
									// entity's model matrix
									float composed_model[16];

									multiply_model_matrices(
										submesh.m_world_matrix,
										item.m_model_matrix,
										composed_model);

									bgfx::setTransform(composed_model);

									bgfx::setVertexBuffer(
										0, p_slot->m_vertex_buffer);
									bgfx::setIndexBuffer(
										p_slot->m_index_buffer,
										submesh.m_index_offset,
										submesh.m_index_count);

									bgfx::setState(_kState);

									bgfx::submit(pass_id, this->m_program);
									++submitted_draw_count;
								}
							}
						}
					}
				}
			}
		}

		// rate-limited submission trace (logs on count changes only) — a
		// headless boot log shows the pass's submission counts
		if (submitted_draw_count != this->m_last_submitted_draw_count)
		{
			KOTEK_MESSAGE_TRACE(
				"[model_static] submitted {} draws", submitted_draw_count);

			this->m_last_submitted_draw_count = submitted_draw_count;
		}
	}

	void zircon_render_graph_pass_model_static_bgfx::build_cube_mesh(
		zircon_model_static_vertex_t* p_vertices,
		KUN_KOTEK uint16_t* p_indices) noexcept
	{
		KOTEK_ASSERT(p_vertices, "must be valid storage");
		KOTEK_ASSERT(p_indices, "must be valid storage");

		if (p_vertices == nullptr || p_indices == nullptr)
			return;

		for (KUN_KOTEK uint8_t vertex_index = 0;
			 vertex_index < kCubeVertexCount; ++vertex_index)
		{
			p_vertices[vertex_index] = _kCubeVertices[vertex_index];
		}

		// two triangles per face quad
		for (KUN_KOTEK uint8_t face_index = 0; face_index < 6; ++face_index)
		{
			const KUN_KOTEK uint16_t base =
				static_cast<KUN_KOTEK uint16_t>(face_index * 4);
			const KUN_KOTEK uint8_t index_offset =
				static_cast<KUN_KOTEK uint8_t>(face_index * 6);

			p_indices[index_offset + 0] = base;
			p_indices[index_offset + 1] = base + 1;
			p_indices[index_offset + 2] = base + 2;
			p_indices[index_offset + 3] = base;
			p_indices[index_offset + 4] = base + 2;
			p_indices[index_offset + 5] = base + 3;
		}
	}

	KUN_KOTEK uint32_t
	zircon_render_graph_pass_model_static_bgfx::collect_draw_items(
		zircon_factory* p_factory, zircon_ecs_context_t* p_context,
		KUN_KOTEK uint32_t entity_count_max_limit,
		zircon_render_pass_model_static_draw_item_t* p_out_items,
		KUN_KOTEK uint32_t out_items_capacity) noexcept
	{
		KOTEK_ASSERT(p_factory, "must be valid");
		KOTEK_ASSERT(p_context, "must be valid");
		KOTEK_ASSERT(p_out_items, "must be valid storage");
		KOTEK_ASSERT(out_items_capacity, "must be non-zero");

		if (p_factory == nullptr || p_context == nullptr ||
			p_out_items == nullptr || out_items_capacity == 0)
		{
			return 0;
		}

		KUN_KOTEK entity_t entity_ids
			[zircon_DEF_RENDER_PASS_MODEL_STATIC_MAX_DRAW_COUNT];

		KUN_KOTEK uint32_t entity_count = p_factory->get_all_entities(
			p_context, entity_count_max_limit, entity_ids,
			zircon_DEF_RENDER_PASS_MODEL_STATIC_MAX_DRAW_COUNT);

		KUN_KOTEK uint32_t written_count = 0;

		for (KUN_KOTEK uint32_t entity_index = 0;
			 entity_index < entity_count &&
			 written_count < out_items_capacity;
			 ++entity_index)
		{
			const KUN_KOTEK entity_t& entity = entity_ids[entity_index];

			if (p_factory->has_component(p_context, entity,
					eZirconComponentType::kzircon_component_geometry) ==
					false ||
				p_factory->has_component(p_context, entity,
					eZirconComponentType::kzircon_component_transform) ==
					false)
			{
				continue;
			}

			zircon_component_geometry* p_geometry =
				static_cast<zircon_component_geometry*>(
					p_factory->get_component_by_enum(p_context, entity,
						eZirconComponentType::
							kzircon_component_geometry));

			zircon_component_transform* p_transform =
				static_cast<zircon_component_transform*>(
					p_factory->get_component_by_enum(p_context, entity,
						eZirconComponentType::
							kzircon_component_transform));

			if (p_geometry == nullptr || p_transform == nullptr)
				continue;

			if (p_geometry->is_enabled() == false ||
				p_geometry->is_visible() == false ||
				p_transform->is_enabled() == false)
			{
				continue;
			}

			// the mesh source: a mesh name routes the entity through
			// the pass's glTF cache (the file resolves at draw time);
			// without one the kBox primitive is the fallback cube and
			// every other geometry kind is skipped silently
			const bool has_mesh_name =
				p_geometry->get_mesh_name()[0] != '\0';

			if (has_mesh_name == false &&
				p_geometry->get_geometry_type() !=
					KUN_KOTEK KUN_CORE eStaticGeometryType::kBox)
			{
				continue;
			}

			const KUN_KOTEK KUN_MATH vec3f_t& position =
				p_transform->get_position();
			const KUN_KOTEK KUN_MATH quatf_t& rotation =
				p_transform->get_rotation();
			const KUN_KOTEK KUN_MATH vec3f_t& scale =
				p_transform->get_scale();

			// model = rotation (bx, column-major, zero translation)
			// with the scale folded into the rotation columns (scale
			// applies first) and the translation written at [12..14] —
			// the 3-argument bx::mtxFromQuaternion overload is NOT used:
			// it stores a negated rotated translation (view-matrix
			// helper), not a model matrix
			float rotation_translation[16];

			bx::mtxFromQuaternion(rotation_translation,
				bx::Quaternion(rotation.x(), rotation.y(), rotation.z(),
					rotation.w()));

			const float scales[3] = {scale.x(), scale.y(), scale.z()};

			float* p_model =
				p_out_items[written_count].m_model_matrix;

			for (int column = 0; column < 4; ++column)
			{
				for (int row = 0; row < 4; ++row)
				{
					float element =
						rotation_translation[column * 4 + row];

					if (column < 3 && row < 3)
						element *= scales[column];

					p_model[column * 4 + row] = element;
				}
			}

			p_model[12] = position.x();
			p_model[13] = position.y();
			p_model[14] = position.z();

			p_out_items[written_count].m_mesh_name.assign(
				p_geometry->get_mesh_name());

			++written_count;
		}

		return written_count;
	}

	const zircon_render_pass_model_static_mesh_slot_t*
	zircon_render_graph_pass_model_static_bgfx::resolve_mesh(
		const char* p_mesh_name) noexcept
	{
		KOTEK_ASSERT(p_mesh_name, "must be valid");

		if (p_mesh_name == nullptr || p_mesh_name[0] == '\0')
			return nullptr;

		// cache hit (failed loads stay recorded so they don't retry per
		// frame)
		for (const auto& slot : this->m_mesh_slots)
		{
			if (slot.m_name.empty())
				break;

			if (slot.m_name == p_mesh_name)
				return slot.m_is_failed ? nullptr : &slot;
		}

		zircon_render_pass_model_static_mesh_slot_t* p_free_slot =
			nullptr;

		for (auto& slot : this->m_mesh_slots)
		{
			if (slot.m_name.empty())
			{
				p_free_slot = &slot;
				break;
			}
		}

		if (p_free_slot == nullptr)
		{
			if (this->m_is_warned_about_mesh_cache_full == false)
			{
				KOTEK_MESSAGE_WARNING(
					"[model_static] the mesh cache is full ({} slots, "
					"'{}' not loaded) — raise "
					"zircon_DEF_RENDER_PASS_MODEL_STATIC_MESH_CACHE_COUNT",
					zircon_DEF_RENDER_PASS_MODEL_STATIC_MESH_CACHE_COUNT,
					p_mesh_name);

				this->m_is_warned_about_mesh_cache_full = true;
			}

			return nullptr;
		}

		p_free_slot->m_name.assign(p_mesh_name);

		KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem =
			this->m_p_manager_main
				? this->m_p_manager_main->GetFileSystem()
				: nullptr;

		if (p_filesystem == nullptr)
		{
			KOTEK_MESSAGE_WARNING(
				"[model_static] no filesystem — mesh '{}' not loaded",
				p_mesh_name);

			p_free_slot->m_is_failed = true;
			return nullptr;
		}

		KUN_KOTEK static_path_t mesh_path;

		KUN_KOTEK KUN_CORE path_for(p_filesystem,
			KUN_KOTEK KUN_CORE eFolderIndex::kFolderIndex_DataGame_Models,
			p_mesh_name, mesh_path);

		zircon_gltf_error_t load_error;

		eZirconGltfLoadStatus load_status = zircon_gltf_load_from_file(
			p_filesystem, mesh_path, this->m_mesh_file_buffer,
			sizeof(this->m_mesh_file_buffer), this->m_mesh_scratch,
			load_error);

		if (load_status != eZirconGltfLoadStatus::kSuccess)
		{
			KOTEK_MESSAGE_WARNING(
				"[model_static] mesh '{}' failed to load (status {}): "
				"{}",
				p_mesh_name, static_cast<int>(load_status),
				load_error.c_str());

			p_free_slot->m_is_failed = true;
			return nullptr;
		}

		// an empty (but valid) model draws nothing and needs no buffers
		if (this->m_mesh_scratch.m_vertices.empty() ||
			this->m_mesh_scratch.m_indices.empty() ||
			this->m_mesh_scratch.m_submeshes.empty())
		{
			KOTEK_MESSAGE_WARNING(
				"[model_static] mesh '{}' holds no drawable geometry",
				p_mesh_name);

			return p_free_slot;
		}

		// upload staging: the decoded mesh is repacked into the pass's
		// vertex format (the loader's texcoords are dropped until a
		// textured technique exists) inside the file scratch — its
		// content was fully decoded, so overwriting it is safe; the
		// 16-bit index array follows the vertex array (the static_assert
		// at the top proves the pair always fits)
		zircon_model_static_vertex_t* p_staging_vertices =
			reinterpret_cast<zircon_model_static_vertex_t*>(
				this->m_mesh_file_buffer);

		const KUN_KOTEK uint32_t vertex_count = static_cast<
			KUN_KOTEK uint32_t>(this->m_mesh_scratch.m_vertices.size());
		const KUN_KOTEK uint32_t index_count = static_cast<
			KUN_KOTEK uint32_t>(this->m_mesh_scratch.m_indices.size());

		for (KUN_KOTEK uint32_t vertex_index = 0;
			 vertex_index < vertex_count; ++vertex_index)
		{
			const zircon_gltf_vertex_t& source =
				this->m_mesh_scratch.m_vertices[vertex_index];

			zircon_model_static_vertex_t& target =
				p_staging_vertices[vertex_index];

			target.m_position[0] = source.m_position[0];
			target.m_position[1] = source.m_position[1];
			target.m_position[2] = source.m_position[2];
			target.m_normal[0] = source.m_normal[0];
			target.m_normal[1] = source.m_normal[1];
			target.m_normal[2] = source.m_normal[2];
			// opaque white until materials drive the color (a later
			// material task — P2g lights, it does not recolor)
			target.m_color_abgr = 0xffffffffu;
		}

		KUN_KOTEK uint16_t* p_staging_indices =
			reinterpret_cast<KUN_KOTEK uint16_t*>(
				this->m_mesh_file_buffer +
				vertex_count * sizeof(zircon_model_static_vertex_t));

		for (KUN_KOTEK uint32_t index_index = 0; index_index < index_count;
			 ++index_index)
		{
			// the loader caps vertices below 65536, so the narrowing
			// can't truncate
			p_staging_indices[index_index] = static_cast<
				KUN_KOTEK uint16_t>(
				this->m_mesh_scratch.m_indices[index_index]);
		}

		p_free_slot->m_vertex_buffer = bgfx::createVertexBuffer(
			bgfx::copy(p_staging_vertices,
				vertex_count * sizeof(zircon_model_static_vertex_t)),
			this->m_layout);

		p_free_slot->m_index_buffer = bgfx::createIndexBuffer(
			bgfx::copy(p_staging_indices,
				index_count * sizeof(KUN_KOTEK uint16_t)));

		if (bgfx::isValid(p_free_slot->m_vertex_buffer) == false ||
			bgfx::isValid(p_free_slot->m_index_buffer) == false)
		{
			KOTEK_MESSAGE_WARNING(
				"[model_static] mesh '{}' failed to upload its buffers",
				p_mesh_name);

			if (bgfx::isValid(p_free_slot->m_vertex_buffer))
			{
				bgfx::destroy(p_free_slot->m_vertex_buffer);
				p_free_slot->m_vertex_buffer = BGFX_INVALID_HANDLE;
			}

			if (bgfx::isValid(p_free_slot->m_index_buffer))
			{
				bgfx::destroy(p_free_slot->m_index_buffer);
				p_free_slot->m_index_buffer = BGFX_INVALID_HANDLE;
			}

			p_free_slot->m_is_failed = true;
			return nullptr;
		}

		for (const auto& submesh : this->m_mesh_scratch.m_submeshes)
		{
			zircon_render_pass_model_static_mesh_slot_t::submesh_t
				target{};

			KUN_KOTEK KUN_KTK memcpy(target.m_world_matrix, submesh.m_world_matrix,
				sizeof(target.m_world_matrix));

			target.m_index_offset = submesh.m_index_offset;
			target.m_index_count = submesh.m_index_count;

			p_free_slot->m_submeshes.push_back(target);
		}

		return p_free_slot;
	}

	void zircon_render_graph_pass_model_static_bgfx::
		multiply_model_matrices(const float* p_a, const float* p_b,
			float* p_out) noexcept
	{
		float result[16];

		for (int row = 0; row < 4; ++row)
		{
			for (int column = 0; column < 4; ++column)
			{
				float sum = 0.0f;

				for (int step = 0; step < 4; ++step)
				{
					sum += p_a[row * 4 + step] * p_b[step * 4 + column];
				}

				result[row * 4 + column] = sum;
			}
		}

		KUN_KOTEK KUN_KTK memcpy(p_out, result, sizeof(result));
	}

	void zircon_render_graph_pass_model_static_bgfx::evaluate_phong(
		const float* p_normal, const float* p_light_dir_from,
		const float* p_view_dir, const float* p_light_color_rgb,
		const float* p_ambient_rgb, float shininess,
		float* p_out_lighting_rgb) noexcept
	{
		KOTEK_ASSERT(p_normal, "must be valid");
		KOTEK_ASSERT(p_light_dir_from, "must be valid");
		KOTEK_ASSERT(p_view_dir, "must be valid");
		KOTEK_ASSERT(p_light_color_rgb, "must be valid");
		KOTEK_ASSERT(p_ambient_rgb, "must be valid");
		KOTEK_ASSERT(p_out_lighting_rgb, "must be valid storage");
		KOTEK_ASSERT(shininess > 0.0f, "must be positive");

		if (p_normal == nullptr || p_light_dir_from == nullptr ||
			p_view_dir == nullptr || p_light_color_rgb == nullptr ||
			p_ambient_rgb == nullptr || p_out_lighting_rgb == nullptr ||
			shininess <= 0.0f)
		{
			return;
		}

		// the shader's formula one to one (model_static.fs.slang — keep
		// the two in sync): Lambert against the direction TO the light
		const float ndotl_raw = -(p_normal[0] * p_light_dir_from[0] +
			p_normal[1] * p_light_dir_from[1] +
			p_normal[2] * p_light_dir_from[2]);
		const float ndotl =
			ndotl_raw < 0.0f ? 0.0f : (ndotl_raw > 1.0f ? 1.0f : ndotl_raw);

		// Phong specular, killed on backfacing normals (reflect() would
		// still peak there); reflect(I, N) = I - 2*dot(N, I)*N
		float specular = 0.0f;

		if (ndotl > 0.0f)
		{
			const float dot_ni = p_normal[0] * p_light_dir_from[0] +
				p_normal[1] * p_light_dir_from[1] +
				p_normal[2] * p_light_dir_from[2];

			float rdotv_raw = 0.0f;

			for (int component = 0; component < 3; ++component)
			{
				const float reflected = p_light_dir_from[component] -
					2.0f * dot_ni * p_normal[component];

				rdotv_raw += reflected * p_view_dir[component];
			}

			const float rdotv = rdotv_raw < 0.0f
				? 0.0f
				: (rdotv_raw > 1.0f ? 1.0f : rdotv_raw);

			specular = KUN_KOTEK KUN_KTK pow(rdotv, shininess);
		}

		for (int component = 0; component < 3; ++component)
		{
			const float lighting = p_ambient_rgb[component] +
				p_light_color_rgb[component] * (ndotl + specular);

			p_out_lighting_rgb[component] =
				lighting < 0.0f ? 0.0f : (lighting > 1.0f ? 1.0f : lighting);
		}
	}

	void zircon_render_graph_pass_model_static_bgfx::compute_camera_position(
		const float* p_view, float* p_out_position) noexcept
	{
		KOTEK_ASSERT(p_view, "must be valid");
		KOTEK_ASSERT(p_out_position, "must be valid storage");

		if (p_view == nullptr || p_out_position == nullptr)
			return;

		// column-major layout: column j row i sits at [j*4+i]; a rigid
		// view inverts to rotation R^T with translation -(R^T * t), and
		// R^T's rows are R's columns
		p_out_position[0] =
			-(p_view[0] * p_view[12] + p_view[1] * p_view[13] +
				p_view[2] * p_view[14]);
		p_out_position[1] =
			-(p_view[4] * p_view[12] + p_view[5] * p_view[13] +
				p_view[6] * p_view[14]);
		p_out_position[2] =
			-(p_view[8] * p_view[12] + p_view[9] * p_view[13] +
				p_view[10] * p_view[14]);
	}

	bgfx::ShaderHandle
	zircon_render_graph_pass_model_static_bgfx::load_shader_blob(
		const char* p_shader_file_name) noexcept
	{
		bgfx::ShaderHandle result = BGFX_INVALID_HANDLE;

		KOTEK_ASSERT(p_shader_file_name, "must be valid");
		KOTEK_ASSERT(this->m_p_manager_main,
			"OnCreateResources must run before loading shaders");

		if (p_shader_file_name == nullptr ||
			this->m_p_manager_main == nullptr)
		{
			return result;
		}

		KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem =
			this->m_p_manager_main->GetFileSystem();

		KOTEK_ASSERT(p_filesystem, "must be valid");

		if (p_filesystem == nullptr)
			return result;

		// the backend-dialect directory of the active renderer — the
		// shader pipeline emits one blob set per backend under
		// shader_cache/bgfx/ (vocabulary per AGENTS.md §5a: vulkan, dx11,
		// dx12, ...)
		const char* p_dialect_directory = nullptr;

		switch (bgfx::getRendererType())
		{
		case bgfx::RendererType::Direct3D11:
		{
			p_dialect_directory = "dx11";
			break;
		}
		case bgfx::RendererType::Direct3D12:
		{
			p_dialect_directory = "dx12";
			break;
		}
		case bgfx::RendererType::OpenGLES:
		{
			p_dialect_directory = "essl";
			break;
		}
		case bgfx::RendererType::OpenGL:
		{
			p_dialect_directory = "glsl";
			break;
		}
		case bgfx::RendererType::Vulkan:
		{
			p_dialect_directory = "vulkan";
			break;
		}
		default:
		{
			break;
		}
		}

		if (p_dialect_directory == nullptr)
		{
			KOTEK_MESSAGE_WARNING(
				"[model_static] no shader-blob dialect directory for "
				"renderer '{}' — shader '{}' not loaded",
				bgfx::getRendererName(bgfx::getRendererType()),
				p_shader_file_name);

			return result;
		}

		KUN_KOTEK static_path_t shader_path;

		KUN_KOTEK KUN_CORE path_for(p_filesystem,
			KUN_KOTEK KUN_CORE eFolderIndex::kFolderIndex_DataUser_ShaderCache,
			"bgfx", shader_path);

		shader_path /= p_dialect_directory;
		shader_path /= p_shader_file_name;

		// an absent blob is an expected pre-pipeline state, not an error —
		// the existence check keeps the (graceful since kotek B0)
		// missing-file read from logging its warning
		if (p_filesystem->Is_Exists(shader_path) == false)
			return result;

		KUN_KOTEK uint8_t
			buffer[zircon_DEF_RENDER_PASS_MODEL_STATIC_SHADER_BIN_MAX_SIZE];

		KUN_KOTEK size_t blob_size = 0;

		bool read_status = KUN_KOTEK KUN_CORE read_file(p_filesystem, shader_path,
			buffer, sizeof(buffer), blob_size);

		if (read_status && blob_size)
		{
			// bgfx::copy hands bgfx its own copy, so the filesystem's
			// buffer is not referenced past this call
			result = bgfx::createShader(bgfx::copy(buffer,
				static_cast<uint32_t>(blob_size)));

			KOTEK_ASSERT(bgfx::isValid(result),
				"shader blob '{}' failed to create — corrupt or "
				"wrong-dialect data?",
				p_shader_file_name);
		}
		else
		{
			KOTEK_MESSAGE_WARNING(
				"[model_static] failed to read shader blob '{}'",
				p_shader_file_name);
		}

		return result;
	}
} // namespace no_streaming
