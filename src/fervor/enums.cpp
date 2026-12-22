#include "fervor/audio.h"
#include "fervor/graphics.h"
#include "fervor/joystick.h"
#include "fervor/keyboard.h"
#include "fervor/mouse.h"
#include "fervor/physics.h"
#include "fervor/system.h"
#include "fervor/touch.h"
#include "fervor/window.h"

#include "audio/Audio.h"
#include "common/pixelformat.h"
#include "data/DataModule.h"
#include "filesystem/Filesystem.h"
#include "font/TrueTypeRasterizer.h"
#include "graphics/Graphics.h"
#include "graphics/ParticleSystem.h"
#include "image/ImageData.h"
#include "joystick/Joystick.h"
#include "keyboard/Keyboard.h"
#include "math/Transform.h"
#include "mouse/Cursor.h"
#include "physics/Body.h"
#include "physics/Joint.h"
#include "physics/Shape.h"
#include "sensor/Sensor.h"
#include "sound/Decoder.h"
#include "system/System.h"
#include "touch/Touch.h"
#include "window/Window.h"

// Defines the string conversions for an enum by forwarding to a scope with
// LOVE's getConstant functions.
#define ENUM_STRINGS(E, SCOPE, L) \
	const char *toString(E value) \
	{ \
		const char *name = "unknown"; \
		SCOPE::getConstant(static_cast<L>(static_cast<int>(value)), name); \
		return name; \
	} \
	bool fromString(const std::string &name, E &value) \
	{ \
		L result; \
		if (!SCOPE::getConstant(name.c_str(), result)) \
			return false; \
		value = static_cast<E>(static_cast<int>(result)); \
		return true; \
	}

// Also checks that the last value matches, which catches values that are added
// to or removed from LOVE's enum.
#define ENUM(E, LAST, SCOPE, L, L_LAST) \
	static_assert((int) E::LAST == (int) L_LAST - 1, "The values of " #E " must match LOVE's."); \
	ENUM_STRINGS(E, SCOPE, L)

namespace fervor
{

ENUM(PixelFormat, ASTC_12x12Srgb, love, love::PixelFormat, love::PIXELFORMAT_MAX_ENUM)

namespace math
{
ENUM(MatrixLayout, ColumnMajor, love::math::Transform, love::math::Transform::MatrixLayout, love::math::Transform::MATRIX_MAX_ENUM)
}

namespace data
{
ENUM(EncodeFormat, Hex, love::data, love::data::EncodeFormat, love::data::ENCODE_MAX_ENUM)
ENUM(CompressedFormat, Deflate, love::data::Compressor, love::data::Compressor::Format, love::data::Compressor::FORMAT_MAX_ENUM)
ENUM(HashFunction, SHA512, love::data::HashFunction, love::data::HashFunction::Function, love::data::HashFunction::FUNCTION_MAX_ENUM)
}

namespace filesystem
{
using love::filesystem::Filesystem;
ENUM(FileType, Other, Filesystem, Filesystem::FileType, Filesystem::FILETYPE_MAX_ENUM)
ENUM(CommonPath, UserDocuments, Filesystem, Filesystem::CommonPath, Filesystem::COMMONPATH_MAX_ENUM)
ENUM(MountPermissions, ReadWrite, Filesystem, Filesystem::MountPermissions, Filesystem::MOUNT_PERMISSIONS_MAX_ENUM)
ENUM(FileMode, Append, love::filesystem::File, love::filesystem::File::Mode, love::filesystem::File::MODE_MAX_ENUM)
ENUM(BufferMode, Full, love::filesystem::File, love::filesystem::File::BufferMode, love::filesystem::File::BUFFER_MAX_ENUM)
}

namespace image
{
ENUM(EncodedFormat, QOI, love::image::ImageData, love::image::FormatHandler::EncodedFormat, love::image::FormatHandler::ENCODED_MAX_ENUM)
}

namespace font
{
using love::font::TrueTypeRasterizer;
ENUM(Hinting, None, TrueTypeRasterizer, TrueTypeRasterizer::Hinting, TrueTypeRasterizer::HINTING_MAX_ENUM)
}

namespace system
{
ENUM(PowerState, Charged, love::system::System, love::system::System::PowerState, love::system::System::POWER_MAX_ENUM)
}

namespace sound
{
ENUM(StreamType, File, love::sound::Decoder, love::sound::Decoder::StreamSource, love::sound::Decoder::STREAM_MAX_ENUM)
}

namespace audio
{
using LoveSource = love::audio::Source;
using LoveEffect = love::audio::Effect;
using LoveFilter = love::audio::Filter;
ENUM(SourceType, Queue, LoveSource, LoveSource::Type, LoveSource::TYPE_MAX_ENUM)
ENUM(TimeUnit, Samples, LoveSource, LoveSource::Unit, LoveSource::UNIT_MAX_ENUM)
ENUM(DistanceModel, ExponentClamped, love::audio::Audio, love::audio::Audio::DistanceModel, love::audio::Audio::DISTANCE_MAX_ENUM)
ENUM(FilterType, Bandpass, LoveFilter, LoveFilter::Type, LoveFilter::TYPE_MAX_ENUM)
ENUM(EffectType, Equalizer, LoveEffect, LoveEffect::Type, LoveEffect::TYPE_MAX_ENUM)
ENUM(Waveform, Square, LoveEffect, LoveEffect::Waveform, LoveEffect::WAVE_MAX_ENUM)
static_assert((int) EffectParameter::EqualizerHighCut == LoveEffect::EFFECT_MAX_ENUM - 1);
}

namespace keyboard
{
using love::keyboard::Keyboard;
ENUM(Scancode, Sleep, Keyboard, Keyboard::Scancode, Keyboard::SCANCODE_MAX_ENUM)
ENUM(ModifierKey, Mode, Keyboard, Keyboard::ModifierKey, Keyboard::MODKEY_MAX_ENUM)
static_assert((int) Key::Sleep == Keyboard::KEY_SLEEP);

const char *toString(Key value)
{
	const char *name = "unknown";
	Keyboard::getConstant((Keyboard::Key) value, name);
	return name;
}

bool fromString(const std::string &name, Key &value)
{
	// LOVE also accepts strings that only start with the character of a key.
	Keyboard::Key key;
	if (!Keyboard::getConstant(name.c_str(), key) || name != toString((Key) key))
		return false;
	value = (Key) key;
	return true;
}

}

namespace mouse
{
ENUM(SystemCursor, Hand, love::mouse::Cursor, love::mouse::Cursor::SystemCursor, love::mouse::Cursor::CURSOR_MAX_ENUM)
}

namespace sensor
{
ENUM(SensorType, Gyroscope, love::sensor::Sensor, love::sensor::Sensor::SensorType, love::sensor::Sensor::SENSOR_MAX_ENUM)
}

namespace touch
{
ENUM(DeviceType, TouchpadRelative, love::touch::Touch, love::touch::Touch::DeviceType, love::touch::Touch::DEVICE_MAX_ENUM)
}

namespace joystick
{
using LoveJoystick = love::joystick::Joystick;
static_assert((int) Hat::LeftDown == LoveJoystick::HAT_LEFTDOWN);
ENUM_STRINGS(Hat, LoveJoystick, LoveJoystick::Hat)
ENUM(JoystickType, Throttle, LoveJoystick, LoveJoystick::JoystickType, LoveJoystick::JOYSTICK_TYPE_MAX_ENUM)
ENUM(GamepadType, JoyconPair, LoveJoystick, LoveJoystick::GamepadType, LoveJoystick::GAMEPAD_TYPE_MAX_ENUM)
ENUM(GamepadAxis, TriggerRight, LoveJoystick, LoveJoystick::GamepadAxis, LoveJoystick::GAMEPAD_AXIS_MAX_ENUM)
ENUM(GamepadButton, Touchpad, LoveJoystick, LoveJoystick::GamepadButton, LoveJoystick::GAMEPAD_BUTTON_MAX_ENUM)
ENUM(InputType, Hat, LoveJoystick, LoveJoystick::InputType, LoveJoystick::INPUT_TYPE_MAX_ENUM)
ENUM(PowerType, Charged, LoveJoystick, LoveJoystick::PowerType, LoveJoystick::POWER_MAX_ENUM)
ENUM(ConnectionType, Wireless, LoveJoystick, LoveJoystick::ConnectionType, LoveJoystick::CONNECTION_MAX_ENUM)
}

namespace window
{
using love::window::Window;
ENUM(FullscreenType, Desktop, Window, Window::FullscreenType, Window::FULLSCREEN_MAX_ENUM)
ENUM(MessageBoxType, Info, Window, Window::MessageBoxType, Window::MESSAGEBOX_MAX_ENUM)
ENUM(FileDialogType, SaveFile, Window, Window::FileDialogType, Window::FILEDIALOG_MAX_ENUM)
ENUM(DisplayOrientation, PortraitFlipped, Window, Window::DisplayOrientation, Window::ORIENTATION_MAX_ENUM)
ENUM(SystemTheme, Dark, Window, Window::SystemTheme, Window::THEME_MAX_ENUM)
}

namespace physics
{
ENUM(BodyType, Kinematic, love::physics::Body, love::physics::Body::Type, love::physics::Body::BODY_MAX_ENUM)
ENUM(ShapeType, Chain, love::physics::Shape, love::physics::Shape::Type, love::physics::Shape::SHAPE_MAX_ENUM)
ENUM(JointType, Motor, love::physics::Joint, love::physics::Joint::Type, love::physics::Joint::JOINT_MAX_ENUM)
}

namespace graphics
{
namespace lg = love::graphics;
using lg::Graphics;
using lg::SamplerState;
ENUM(Renderer, Vulkan, lg, lg::Renderer, lg::RENDERER_MAX_ENUM)
ENUM(DrawMode, Fill, Graphics, Graphics::DrawMode, Graphics::DRAW_MAX_ENUM)
ENUM(ArcMode, Pie, Graphics, Graphics::ArcMode, Graphics::ARC_MAX_ENUM)
ENUM(LineStyle, Smooth, Graphics, Graphics::LineStyle, Graphics::LINE_MAX_ENUM)
ENUM(LineJoin, Bevel, Graphics, Graphics::LineJoin, Graphics::LINE_JOIN_MAX_ENUM)
ENUM(StackType, Transform, Graphics, Graphics::StackType, Graphics::STACK_MAX_ENUM)
ENUM(AlignMode, Justify, lg::Font, lg::Font::AlignMode, lg::Font::ALIGN_MAX_ENUM)
ENUM(BlendMode, Custom, lg, lg::BlendMode, lg::BLEND_MAX_ENUM)
ENUM(BlendAlphaMode, Premultiplied, lg, lg::BlendAlpha, lg::BLENDALPHA_MAX_ENUM)
ENUM(BlendFactor, SrcAlphaSaturated, lg, lg::BlendFactor, lg::BLENDFACTOR_MAX_ENUM)
ENUM(BlendOperation, Max, lg, lg::BlendOperation, lg::BLENDOP_MAX_ENUM)
ENUM(StencilMode, Custom, lg, lg::StencilMode, lg::STENCIL_MODE_MAX_ENUM)
ENUM(StencilAction, Invert, lg, lg::StencilAction, lg::STENCIL_MAX_ENUM)
ENUM(CompareMode, Never, lg, lg::CompareMode, lg::COMPARE_MAX_ENUM)
ENUM(CullMode, Front, lg, lg::CullMode, lg::CULL_MAX_ENUM)
ENUM(Winding, CounterClockwise, lg, lg::Winding, lg::WINDING_MAX_ENUM)
ENUM(FilterMode, Nearest, SamplerState, SamplerState::FilterMode, SamplerState::FILTER_MAX_ENUM)
ENUM(MipmapFilterMode, Nearest, SamplerState, SamplerState::MipmapFilterMode, SamplerState::MIPMAP_FILTER_MAX_ENUM)
ENUM(WrapMode, MirroredRepeat, SamplerState, SamplerState::WrapMode, SamplerState::WRAP_MAX_ENUM)
ENUM(TextureType, Cube, lg::Texture, lg::TextureType, lg::TEXTURE_MAX_ENUM)
ENUM(MipmapMode, Auto, lg::Texture, lg::Texture::MipmapsMode, lg::Texture::MIPMAPS_MAX_ENUM)
ENUM(PrimitiveType, Points, lg, lg::PrimitiveType, lg::PRIMITIVE_MAX_ENUM)
ENUM(AttributeStep, PerInstance, lg, lg::AttributeStep, lg::STEP_MAX_ENUM)
ENUM(DataUsage, Readback, lg, lg::BufferDataUsage, lg::BUFFERDATAUSAGE_MAX_ENUM)
ENUM(IndexDataType, Uint32, lg, lg::IndexDataType, lg::INDEX_MAX_ENUM)
ENUM(DataFormat, BoolVec4, lg, lg::DataFormat, lg::DATAFORMAT_MAX_ENUM)
ENUM(ShaderStage, Compute, lg::ShaderStage, lg::ShaderStageType, lg::SHADERSTAGE_MAX_ENUM)
ENUM(ParticleInsertMode, Random, lg::ParticleSystem, lg::ParticleSystem::InsertMode, lg::ParticleSystem::INSERT_MODE_MAX_ENUM)
ENUM(AreaDistribution, BorderRectangle, lg::ParticleSystem, lg::ParticleSystem::AreaSpreadDistribution, lg::ParticleSystem::DISTRIBUTION_MAX_ENUM)
ENUM(Feature, ShaderLayer, Graphics, Graphics::Feature, Graphics::FEATURE_MAX_ENUM)
ENUM(SystemLimit, Anisotropy, Graphics, Graphics::SystemLimit, Graphics::LIMIT_MAX_ENUM)
}

}
