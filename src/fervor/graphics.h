#pragma once

#include "internal.h"

#include "fervor/graphics.h"

#include "graphics/Buffer.h"
#include "graphics/Font.h"
#include "graphics/Graphics.h"
#include "graphics/GraphicsReadback.h"
#include "graphics/Mesh.h"
#include "graphics/ParticleSystem.h"
#include "graphics/Quad.h"
#include "graphics/Shader.h"
#include "graphics/SpriteBatch.h"
#include "graphics/TextBatch.h"
#include "graphics/Texture.h"
#include "graphics/Video.h"

namespace fervor
{
namespace graphics
{

namespace lg = love::graphics;
using LoveBuffer = lg::Buffer;
using LoveFont = lg::Font;
using LoveGraphics = lg::Graphics;
using LoveMesh = lg::Mesh;
using LoveShader = lg::Shader;
using LoveTexture = lg::Texture;

LoveGraphics *instance();
// Throws if there is no window yet.
LoveGraphics *createdInstance();

std::vector<love::font::ColoredString> toLove(const Text &text);
lg::SamplerState setFilter(lg::SamplerState state, FilterMode min, FilterMode mag, int anisotropy);
Filter getFilter(const lg::SamplerState &state);

}
}
