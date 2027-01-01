#pragma once

// The OpenGL functions the backend calls (docs/native_rhi.md 7), loaded through SDL_GL_GetProcAddress once a context is
// current. The declarations come from Khronos's glcorearb.h (thirdparty/khronos); the pointers live in this
// namespace under the functions' own names, so the backend's code reads as plain OpenGL.
//
// Three lists: what OpenGL 3.3 core has (both tiers need all of it), what OpenGL 4.3 core adds (the 4.3 tier needs all
// of it), and what is used only where the driver has it (persistent mapping, clip control, debug output).

#if defined(_WIN32) && !defined(APIENTRY)
#define APIENTRY __stdcall  // what windows.h would define, without including it
#endif
#include <GL/glcorearb.h>

#include <string>

#define DETIP_GL_CORE33(X) \
  X(PFNGLGETSTRINGPROC, glGetString) \
  X(PFNGLGETSTRINGIPROC, glGetStringi) \
  X(PFNGLGETINTEGERVPROC, glGetIntegerv) \
  X(PFNGLGETERRORPROC, glGetError) \
  X(PFNGLENABLEPROC, glEnable) \
  X(PFNGLDISABLEPROC, glDisable) \
  X(PFNGLENABLEIPROC, glEnablei) \
  X(PFNGLDISABLEIPROC, glDisablei) \
  X(PFNGLVIEWPORTPROC, glViewport) \
  X(PFNGLSCISSORPROC, glScissor) \
  X(PFNGLDEPTHRANGEPROC, glDepthRange) \
  X(PFNGLCLEARBUFFERFVPROC, glClearBufferfv) \
  X(PFNGLCLEARBUFFERIVPROC, glClearBufferiv) \
  X(PFNGLCLEARBUFFERFIPROC, glClearBufferfi) \
  X(PFNGLCOLORMASKIPROC, glColorMaski) \
  X(PFNGLDEPTHMASKPROC, glDepthMask) \
  X(PFNGLDEPTHFUNCPROC, glDepthFunc) \
  X(PFNGLSTENCILFUNCSEPARATEPROC, glStencilFuncSeparate) \
  X(PFNGLSTENCILOPSEPARATEPROC, glStencilOpSeparate) \
  X(PFNGLSTENCILMASKSEPARATEPROC, glStencilMaskSeparate) \
  X(PFNGLCULLFACEPROC, glCullFace) \
  X(PFNGLFRONTFACEPROC, glFrontFace) \
  X(PFNGLPOLYGONOFFSETPROC, glPolygonOffset) \
  X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate) \
  X(PFNGLBLENDEQUATIONSEPARATEPROC, glBlendEquationSeparate) \
  X(PFNGLBLENDCOLORPROC, glBlendColor) \
  X(PFNGLPIXELSTOREIPROC, glPixelStorei) \
  X(PFNGLREADPIXELSPROC, glReadPixels) \
  X(PFNGLREADBUFFERPROC, glReadBuffer) \
  X(PFNGLDRAWBUFFERSPROC, glDrawBuffers) \
  X(PFNGLFLUSHPROC, glFlush) \
  X(PFNGLFINISHPROC, glFinish) \
  X(PFNGLGENTEXTURESPROC, glGenTextures) \
  X(PFNGLDELETETEXTURESPROC, glDeleteTextures) \
  X(PFNGLBINDTEXTUREPROC, glBindTexture) \
  X(PFNGLACTIVETEXTUREPROC, glActiveTexture) \
  X(PFNGLTEXPARAMETERIPROC, glTexParameteri) \
  X(PFNGLTEXIMAGE2DPROC, glTexImage2D) \
  X(PFNGLTEXIMAGE3DPROC, glTexImage3D) \
  X(PFNGLTEXSUBIMAGE2DPROC, glTexSubImage2D) \
  X(PFNGLTEXSUBIMAGE3DPROC, glTexSubImage3D) \
  X(PFNGLCOMPRESSEDTEXIMAGE2DPROC, glCompressedTexImage2D) \
  X(PFNGLCOMPRESSEDTEXIMAGE3DPROC, glCompressedTexImage3D) \
  X(PFNGLCOMPRESSEDTEXSUBIMAGE2DPROC, glCompressedTexSubImage2D) \
  X(PFNGLCOMPRESSEDTEXSUBIMAGE3DPROC, glCompressedTexSubImage3D) \
  X(PFNGLGENSAMPLERSPROC, glGenSamplers) \
  X(PFNGLDELETESAMPLERSPROC, glDeleteSamplers) \
  X(PFNGLBINDSAMPLERPROC, glBindSampler) \
  X(PFNGLSAMPLERPARAMETERIPROC, glSamplerParameteri) \
  X(PFNGLSAMPLERPARAMETERFPROC, glSamplerParameterf) \
  X(PFNGLSAMPLERPARAMETERFVPROC, glSamplerParameterfv) \
  X(PFNGLGENBUFFERSPROC, glGenBuffers) \
  X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) \
  X(PFNGLBINDBUFFERPROC, glBindBuffer) \
  X(PFNGLBUFFERDATAPROC, glBufferData) \
  X(PFNGLBUFFERSUBDATAPROC, glBufferSubData) \
  X(PFNGLBINDBUFFERRANGEPROC, glBindBufferRange) \
  X(PFNGLBINDBUFFERBASEPROC, glBindBufferBase) \
  X(PFNGLMAPBUFFERRANGEPROC, glMapBufferRange) \
  X(PFNGLUNMAPBUFFERPROC, glUnmapBuffer) \
  X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) \
  X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays) \
  X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
  X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
  X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray) \
  X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) \
  X(PFNGLVERTEXATTRIBIPOINTERPROC, glVertexAttribIPointer) \
  X(PFNGLVERTEXATTRIBDIVISORPROC, glVertexAttribDivisor) \
  X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
  X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) \
  X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
  X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
  X(PFNGLFRAMEBUFFERTEXTURELAYERPROC, glFramebufferTextureLayer) \
  X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
  X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) \
  X(PFNGLCREATESHADERPROC, glCreateShader) \
  X(PFNGLDELETESHADERPROC, glDeleteShader) \
  X(PFNGLSHADERSOURCEPROC, glShaderSource) \
  X(PFNGLCOMPILESHADERPROC, glCompileShader) \
  X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
  X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
  X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
  X(PFNGLDELETEPROGRAMPROC, glDeleteProgram) \
  X(PFNGLATTACHSHADERPROC, glAttachShader) \
  X(PFNGLDETACHSHADERPROC, glDetachShader) \
  X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
  X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
  X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) \
  X(PFNGLUSEPROGRAMPROC, glUseProgram) \
  X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
  X(PFNGLUNIFORM1IPROC, glUniform1i) \
  X(PFNGLGETUNIFORMBLOCKINDEXPROC, glGetUniformBlockIndex) \
  X(PFNGLUNIFORMBLOCKBINDINGPROC, glUniformBlockBinding) \
  X(PFNGLGETACTIVEUNIFORMBLOCKIVPROC, glGetActiveUniformBlockiv) \
  X(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced) \
  X(PFNGLDRAWELEMENTSINSTANCEDBASEVERTEXPROC, glDrawElementsInstancedBaseVertex) \
  X(PFNGLFENCESYNCPROC, glFenceSync) \
  X(PFNGLCLIENTWAITSYNCPROC, glClientWaitSync) \
  X(PFNGLDELETESYNCPROC, glDeleteSync) \
  X(PFNGLGENQUERIESPROC, glGenQueries) \
  X(PFNGLDELETEQUERIESPROC, glDeleteQueries) \
  X(PFNGLQUERYCOUNTERPROC, glQueryCounter) \
  X(PFNGLGETQUERYOBJECTUI64VPROC, glGetQueryObjectui64v)

#define DETIP_GL_CORE43(X) \
  X(PFNGLBINDVERTEXBUFFERPROC, glBindVertexBuffer) \
  X(PFNGLVERTEXATTRIBFORMATPROC, glVertexAttribFormat) \
  X(PFNGLVERTEXATTRIBIFORMATPROC, glVertexAttribIFormat) \
  X(PFNGLVERTEXATTRIBBINDINGPROC, glVertexAttribBinding) \
  X(PFNGLVERTEXBINDINGDIVISORPROC, glVertexBindingDivisor) \
  X(PFNGLCOPYIMAGESUBDATAPROC, glCopyImageSubData) \
  X(PFNGLTEXSTORAGE2DPROC, glTexStorage2D) \
  X(PFNGLTEXSTORAGE3DPROC, glTexStorage3D) \
  X(PFNGLMULTIDRAWARRAYSINDIRECTPROC, glMultiDrawArraysIndirect) \
  X(PFNGLMULTIDRAWELEMENTSINDIRECTPROC, glMultiDrawElementsIndirect) \
  X(PFNGLBLENDFUNCSEPARATEIPROC, glBlendFuncSeparatei) \
  X(PFNGLBLENDEQUATIONSEPARATEIPROC, glBlendEquationSeparatei) \
  X(PFNGLVIEWPORTINDEXEDFPROC, glViewportIndexedf) \
  X(PFNGLDISPATCHCOMPUTEPROC, glDispatchCompute) \
  X(PFNGLMEMORYBARRIERPROC, glMemoryBarrier)

#define DETIP_GL_OPTIONAL(X) \
  X(PFNGLBUFFERSTORAGEPROC, glBufferStorage) \
  X(PFNGLCLIPCONTROLPROC, glClipControl) \
  X(PFNGLDEBUGMESSAGECALLBACKPROC, glDebugMessageCallback) \
  X(PFNGLDEBUGMESSAGECONTROLPROC, glDebugMessageControl) \
  X(PFNGLOBJECTLABELPROC, glObjectLabel)

namespace detip::native::render::rhi::gl {

#define DETIP_GL_DECLARE(type, name) extern type name;
DETIP_GL_CORE33(DETIP_GL_DECLARE)
DETIP_GL_CORE43(DETIP_GL_DECLARE)
DETIP_GL_OPTIONAL(DETIP_GL_DECLARE)
#undef DETIP_GL_DECLARE

// Loads every function for the context current on this thread: the 3.3 list always, the 4.3 list when `core43`, the
// optional list where the driver has it. False with `missing` naming the first required function the driver lacks.
bool LoadFunctions(bool core43, std::string* missing);

}  // namespace detip::native::render::rhi::gl
