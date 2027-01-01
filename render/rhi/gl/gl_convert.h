#pragma once

// The interface's descriptions as OpenGL's (rhi.h to glcorearb.h), one function a kind.

#include "render/rhi/gl/gl_loader.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::rhi::gl {

// A texture format as OpenGL stores it, and how texels of it are handed over and read back: the internal format, and
// for uncompressed formats the client format and type (GL_BGRA for the BGRA formats, so their bytes go up and come back
// as they are). `compressed` formats go through glCompressedTex*.
struct TextureFormat {
  GLenum internal = 0;
  GLenum format = 0;
  GLenum type = 0;
  bool compressed = false;
};

TextureFormat ToGl(Format format);
GLenum TargetOf(TextureType type);

// A vertex attribute: its component count, type, whether bytes are normalised to 0 to 1, and whether the shader reads
// integers (glVertexAttribI*).
struct AttributeFormat {
  GLint size = 4;
  GLenum type = GL_FLOAT;
  GLboolean normalised = GL_FALSE;
  bool integer = false;
};

AttributeFormat ToGl(VertexFormat format);
GLenum ToGl(Compare compare);
GLenum ToGl(StencilOp op);
GLenum ToGl(BlendFactor factor);
GLenum ToGl(BlendOp op);
GLenum ToGl(Address address);
GLenum ToGl(Primitive primitive);
GLenum MinFilterOf(const SamplerDesc& desc);
// The interface's winding is Direct3D's, on a picture laid out top row first. The backend draws that same layout with y
// turned around in the vertex shaders, which mirrors every triangle, so a winding is OpenGL's opposite one.
GLenum FrontFaceOf(FrontFace front);

}  // namespace detip::native::render::rhi::gl
