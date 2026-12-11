#pragma once

#include <kotek.core.math/include/kotek_core_math.h>
#include <kotek.core.defines.static.cpp/include/kotek_core_defines_static_cpp.h>
#include <kotek.core.containers.string/include/kotek_core_containers_string.h>
#include <kotek.core.defines_dependent.ecs/include/kotek_core_defines_dependent_ecs.h>

#include "zircon_component_interface.h"

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkMainManager;
KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

class zircon_component_camera : public zircon_component_interface
{
public:
	zircon_component_camera(void);
	~zircon_component_camera(void);

	KUN_KOTEK uint8_t get_component_type(void) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

	float get_yaw(void) const noexcept;
	void set_yaw(float value) noexcept;

	float get_pitch(void) const noexcept;
	void set_pitch(float value) noexcept;

	/// @brief \~english the quaternion rotation representation (task Z20,
	/// kSDK_Feature_SDKCamera_Rotation_Quaternion): the editor camera
	/// driver accumulates mouse deltas into this quat instead of
	/// yaw/pitch when the feature is on; identity == the euler defaults
	/// (yaw=-90, pitch=0, forward -Z)
	const KUN_KOTEK KUN_KTK KUN_MATH quatf_t& get_rotation_quaternion(void
	) const noexcept;
	void set_rotation_quaternion(
		const KUN_KOTEK KUN_KTK KUN_MATH quatf_t& rotation
	) noexcept;

	float get_plane_near(void) const noexcept;
	void set_plane_near(float value) noexcept;

	float get_plane_far(void) const noexcept;
	void set_plane_far(float value) noexcept;

	float get_field_of_view(void) const noexcept;
	void set_field_of_view(float value) noexcept;

	const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& get_front(void) const noexcept;
	void set_front(const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& vector) noexcept;

	const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& get_up(void) const noexcept;
	void set_up(const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& vector) noexcept;

	const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& get_right(void) const noexcept;
	void set_right(const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& data) noexcept;

	const KUN_KOTEK KUN_KTK KUN_MATH mat4x4f_t& get_view(void) const noexcept;
	void set_view(const KUN_KOTEK KUN_KTK KUN_MATH mat4x4f_t& matrix) noexcept;

	const KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f& get_projection(void) const noexcept;
	void set_projection(const KUN_KOTEK KUN_KTK KUN_MATH mat4x4f_t& matrix) noexcept;

private:
	bool m_is_enabled;
	float m_plane_near;
	float m_plane_far;
	float m_fov;
	float m_yaw;
	float m_pitch;
	KUN_KOTEK KUN_KTK KUN_MATH vec3f_t m_front;
	KUN_KOTEK KUN_KTK KUN_MATH vec3f_t m_right;
	KUN_KOTEK KUN_KTK KUN_MATH vec3f_t m_up;
	KUN_KOTEK KUN_KTK KUN_MATH mat4x4f_t m_view;
	KUN_KOTEK KUN_KTK KUN_MATH mat4x4f_t m_projection;
	KUN_KOTEK KUN_KTK KUN_MATH quatf_t m_rotation_quaternion;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(const KUN_KOTEK KUN_KTK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_KTK KUN_JSON value& write_to, const zircon_component_camera& data)
{
	// Build directly in the destination resource. A temporary DOM plus the
	// final copy needs two live allocations and overflows the embedded buffer.
	KUN_KOTEK KUN_KTK KUN_JSON object camera(write_to.storage());

	camera[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_IS_ENABLED] =
		data.is_enabled();
	camera[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_PLANE_NEAR] =
		data.get_plane_near();
	camera[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_PLANE_FAR] =
		data.get_plane_far();
	camera[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_FOV] =
		data.get_field_of_view();
	camera[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_YAW] = data.get_yaw();
	camera[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_PITCH] = data.get_pitch();
	camera[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_FRONT] =
		KUN_KOTEK KUN_KTK KUN_JSON value_from(data.get_front());
	camera[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_UP] =
		KUN_KOTEK KUN_KTK KUN_JSON value_from(data.get_up());
	camera[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_ROTATION_QUATERNION] =
		KUN_KOTEK KUN_KTK KUN_JSON value_from(data.get_rotation_quaternion());

	write_to = KUN_KOTEK KUN_KTK move(camera);
}

inline zircon_component_camera tag_invoke(
	const KUN_KOTEK KUN_KTK KUN_JSON value_to_tag<zircon_component_camera>&,
	const KUN_KOTEK KUN_KTK KUN_JSON value& read_from)
{
	auto camera = read_from.as_object();

	zircon_component_camera result;

	result.set_enabled(
		camera.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_IS_ENABLED)
			.as_bool());
	result.set_plane_far(
		camera.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_PLANE_FAR)
			.to_number<float>());
	result.set_plane_near(
		camera.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_PLANE_NEAR)
			.to_number<float>());
	result.set_field_of_view(
		camera.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_FOV)
			.to_number<float>());
	result.set_yaw(camera.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_YAW)
			.to_number<float>());
	result.set_pitch(camera.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_PITCH)
			.to_number<float>());
	result.set_front(KUN_KOTEK KUN_KTK KUN_JSON value_to<KUN_KOTEK KUN_KTK KUN_MATH vec3f_t>(
		camera.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_FRONT)));
	result.set_up(KUN_KOTEK KUN_KTK KUN_JSON value_to<KUN_KOTEK KUN_KTK KUN_MATH vec3f_t>(
		camera.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_UP)));
	result.set_rotation_quaternion(
		KUN_KOTEK KUN_KTK KUN_JSON value_to<KUN_KOTEK KUN_KTK KUN_MATH quatf_t>(
			camera.at(
				ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CAMERA_FIELD_M_ROTATION_QUATERNION)));

	return result;
}
#endif
