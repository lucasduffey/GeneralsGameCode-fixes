/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// The effects on the whole view, for all platforms: black and white, motion blur and cross-fading. The scene is drawn to a
// texture of the size of the screen, and then the texture to the screen. W3DShaderManager.cpp has a version of the black
// and white filter with a pixel shader, which only works with Direct3D 8.

#include "WW3D2/assetmgr.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/rendererdefs.h"
#include "WW3D2/vertmaterial.h"
#include "Lib/BaseType.h"
#include "Common/GlobalData.h"
#include "GameClient/CommandXlat.h"
#include "GameClient/Display.h"
#include "GameClient/View.h"
#include "GameClient/Water.h"
#include "GameLogic/GameLogic.h"
#include "W3DDevice/GameClient/W3DCustomScene.h"
#include "W3DDevice/GameClient/W3DFixedFunctionShaders.h"
#include "W3DDevice/GameClient/W3DShaderManager.h"

W3DFilterInterface *W3DFilters[FT_MAX];
FilterTypes W3DShaderManager::m_currentFilter=FT_NULL_FILTER; ///< Last filter that was set.
Bool W3DShaderManager::m_renderingToTexture = false;
TextureClass *W3DShaderManager::m_renderTexture=nullptr;		///<texture into which rendering will be redirected.

// The corners of the tactical viewport for a triangle strip, with the part of a texture of the size of the screen.
void W3DShaderManager::setViewportCorners(RenderScreenTexturedVertex (&v)[4], UnsignedInt color)
{
	Int left, top;
	TheTacticalView->getOrigin(&left,&top);
	const Int right = left + TheTacticalView->getWidth();
	const Int bottom = top + TheTacticalView->getHeight();

	const Int x[4] = { right, right, left, left };
	const Int y[4] = { bottom, top, bottom, top };

	for (Int i=0; i<4; i++)
	{
		v[i].x = x[i]-0.5f;
		v[i].y = y[i]-0.5f;
		v[i].z = 0.0f;
		v[i].rhw = 1.0f;
		v[i].color = color;
		v[i].uv[0].u = (Real)x[i]/(Real)TheDisplay->getWidth();
		v[i].uv[0].v = (Real)y[i]/(Real)TheDisplay->getHeight();
		v[i].uv[1].u = 0.0f;
		v[i].uv[1].v = 0.0f;
	}
}

class ScreenDefaultFilter : public W3DFilterInterface
{
public:
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual Bool preRender(Bool &skipRender, CustomScenePassModes &scenePassMode) override; ///< Set up at start of render.  Only applies to screen filter shaders.
	virtual Bool postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender) override; ///< Called after render.  Only applies to screen filter shaders.
	virtual Bool setup(FilterModes mode) override {return true;} ///< Called when the filter is started, one time before the first prerender.
protected:
	virtual Int set(FilterModes mode) override;		///<setup shader for the specified rendering pass.
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
};

ScreenDefaultFilter screenDefaultFilter;

///Default filter that just renders screen to off-screen texture and then copies it the the screen.
///Useful because we added some full-time unit effects (microwave tank smudge) to Generals MD that need access
///to the background as a texture.  This filter makes that texture always available for these effects.
Int ScreenDefaultFilter::init()
{
	if (!W3DShaderManager::canRenderToTexture()) {
		// Have to be able to render to texture.
		return FALSE;
	}

	W3DFilters[FT_VIEW_DEFAULT]=&screenDefaultFilter;

	return TRUE;
}

Bool ScreenDefaultFilter::preRender(Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	// TheSuperHackers @bugfix Disable Render To Texture redirection for the default filter
	// When MSAA is forced by Nvidia driver profile depth buffer is multisampled internally.
	// Rendering to non-MSAA texture with this depth buffer corrupts depth testing producing black screen
	// The smudge system has its own Copy path that works without Render To Texture.
	return FALSE;
}

Bool ScreenDefaultFilter::postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender)
{
	TextureClass *tex = W3DShaderManager::endRenderToTexture();
	DEBUG_ASSERTCRASH(tex, ("Require rendered texture."));
	if (!tex) return false;
	if (!set(mode)) return false;

	RenderScreenTexturedVertex v[4];
	Renderer::Bind_Texture_Raw(0, tex);	//previously rendered frame inside this texture

	W3DShaderManager::setViewportCorners(v, 0xffffffff);

	Renderer::Draw_Screen_Space_Strip(v, 4);

	reset();
	return true;
}

Int ScreenDefaultFilter::set(FilterModes mode)
{
	VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
	Renderer::Set_Material(vmat);
	REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
	Renderer::Set_Shader(ShaderClass::_PresetOpaqueShader);
	Renderer::Set_Texture(0,nullptr);
	Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

	Renderer::Set_Depth_Compare(RenderCompare_Always);
	Renderer::Set_Depth_Write_Enable(false);
	Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

	return true;
}

void ScreenDefaultFilter::reset()
{
	Renderer::Bind_Texture_Raw(0, nullptr);	//previously rendered frame inside this texture
	Renderer::Invalidate_Cached_Render_States();
}

/*=========  ScreenBWFilter	=============================================================*/
///converts viewport to black & white.

Int ScreenBWFilter::m_fadeFrames;
Int ScreenBWFilter::m_curFadeFrame;
Real ScreenBWFilter::m_curFadeValue;
Int ScreenBWFilter::m_fadeDirection;

ScreenBWFilter screenBWFilter;

Int ScreenBWFilter::init()
{
	m_curFadeFrame = 0;

	if (!W3DShaderManager::canRenderToTexture()) {
		// Have to be able to render to texture.
		return false;
	}

	W3DFilters[FT_VIEW_BW_FILTER]=this;
	return TRUE;
}

Bool ScreenBWFilter::preRender(Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	skipRender = false;
	W3DShaderManager::startRenderToTexture();
	return true;
}

Bool ScreenBWFilter::postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender)
{
	TextureClass *tex = W3DShaderManager::endRenderToTexture();
	DEBUG_ASSERTCRASH(tex, ("Require rendered texture."));
	if (!tex) return false;
	if (!set(mode)) return false;

	RenderScreenTexturedVertex v[4];

	W3DShaderManager::setViewportCorners(v, (((Int)((1.0f-m_curFadeValue) * 255.0f))<<24) | 0x00ffffff);	//store alpha value

	//Draw B&W version first
	Renderer::Set_Texture_Stages_Grayscale();

	Renderer::Bind_Texture_Raw(0, tex);	//previously rendered frame inside this texture

	Renderer::Draw_Screen_Space_Strip(v, 4);

	//Draw normal view blended by current fade level
	ShaderClass::Invalidate();	//reset DOT3 blend from above.
	ShaderClass shader=ShaderClass::_PresetAlphaShader;
	shader.Set_Depth_Compare(ShaderClass::PASS_ALWAYS);
	Renderer::Set_Shader(shader);
	Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices
	//replace texture alpha with vertex alpha
	Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_SelectArg2);

	Renderer::Draw_Screen_Space_Strip(v, 4);

	reset();
	return true;
}

Int ScreenBWFilter::set(FilterModes mode)
{
	if (mode > FM_NULL_MODE)
	{
		//rendering a quad with redirected rendering surface tinted by pixel shader

		if (m_fadeDirection > 0)
		{
			//turning effect on
			m_curFadeFrame++;
			Int fade = m_curFadeFrame;

			if (fade<m_fadeFrames)
			{
				m_curFadeValue = (Real)fade/(Real)m_fadeFrames;
			}
			else
			{
				m_curFadeFrame = 0;
				m_curFadeValue = 1.0f;
				m_fadeDirection = 0;
			}
		}
		else
		if (m_fadeDirection < 0)
		{
			//turning effect off
			m_curFadeFrame++;
			Int fade = m_curFadeFrame;
			if (fade<m_fadeFrames)
			{
				m_curFadeValue = 1.0f - (Real)fade/(Real)m_fadeFrames;
			}
			else
			{	m_curFadeValue = 0.0f;
				TheTacticalView->setViewFilterMode(FM_NULL_MODE);
				TheTacticalView->setViewFilter(FT_NULL_FILTER);
				m_curFadeFrame = 0;
				m_fadeDirection = 0;
			}
		}

		VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
		Renderer::Set_Material(vmat);
		REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
		Renderer::Set_Shader(ShaderClass::_PresetOpaqueShader);
		Renderer::Set_Texture(0,nullptr);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		Renderer::Set_Depth_Compare(RenderCompare_Always);
		Renderer::Set_Depth_Write_Enable(false);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		return true;
	}
	return false;
}

void ScreenBWFilter::reset()
{
	Renderer::Bind_Texture_Raw(0, nullptr);	//previously rendered frame inside this texture
	Renderer::Invalidate_Cached_Render_States();
}

/*=========  ScreenCrossFadeFilter	=============================================================*/
///Fades screen between 2 different views of the scene with both being visible at once.

Int ScreenCrossFadeFilter::m_fadeFrames;
Int ScreenCrossFadeFilter::m_curFadeFrame;
Real ScreenCrossFadeFilter::m_curFadeValue;
Int ScreenCrossFadeFilter::m_fadeDirection;
TextureClass *ScreenCrossFadeFilter::m_fadePatternTexture=nullptr;
Bool ScreenCrossFadeFilter::m_skipRender = FALSE;

ScreenCrossFadeFilter screenCrossFadeFilter;

Int ScreenCrossFadeFilter::init()
{
	if (!TheDisplay)
		return FALSE;	//effect is useless without a view so no point initializing for the WB, etc.

	m_curFadeFrame = 0;

	if (!W3DShaderManager::canRenderToTexture())
		// Have to be able to render to texture.
		return FALSE;

	//Load an alpha mask texture that will mix foreground/background views.
	m_fadePatternTexture=WW3DAssetManager::Get_Instance()->Get_Texture("exmask_g.tga");
	if (!m_fadePatternTexture)
		return FALSE;
	m_fadePatternTexture->Get_Filter().Set_U_Addr_Mode(TextureFilterClass::TEXTURE_ADDRESS_CLAMP);
	m_fadePatternTexture->Get_Filter().Set_V_Addr_Mode(TextureFilterClass::TEXTURE_ADDRESS_CLAMP);
	m_fadePatternTexture->Get_Filter().Set_Mip_Mapping(TextureFilterClass::FILTER_TYPE_NONE);

	W3DFilters[FT_VIEW_CROSSFADE]=&screenCrossFadeFilter;

	return TRUE;
}

Bool ScreenCrossFadeFilter::updateFadeLevel()
{
	if (m_fadeDirection > 0)
	{
		//turning effect on
		m_curFadeFrame++;
		Int fade = m_curFadeFrame;

		if (fade<m_fadeFrames)
		{
			m_curFadeValue = (Real)fade/(Real)m_fadeFrames;
		}
		else
		{
			m_curFadeFrame = 0;
			m_curFadeValue = 1.0f;
			m_fadeDirection = 0;
			return false;
		}
	}
	else
	if (m_fadeDirection < 0)
	{
		//turning effect off
		Int fade = m_curFadeFrame;
		if (fade<m_fadeFrames)
		{
			m_curFadeValue = 1.0f - (Real)fade/(Real)m_fadeFrames;
			m_curFadeFrame++;
		}
		else
		{	m_curFadeValue = 0.0f;
			TheTacticalView->setViewFilterMode(FM_NULL_MODE);
			TheTacticalView->setViewFilter(FT_NULL_FILTER);
			m_curFadeFrame = 0;
			m_fadeDirection = 0;
			return false;
		}
	}
	return true;
}

Bool ScreenCrossFadeFilter::preRender(Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	if (updateFadeLevel())
	{
		//if fade has not completed
		W3DShaderManager::startRenderToTexture();
		scenePassMode=SCENE_PASS_ALPHA_MASK;
		skipRender = false;
		m_skipRender=true;	//tell the postRender function not to draw into framebuffer yet.
		return true;
	}
	//fade must have completed
	return true;
}

Bool ScreenCrossFadeFilter::postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender)
{
	TextureClass * tex;

	if (m_skipRender)
	{
		//don't render anything to frame buffer because we still need to draw the new scene
		//that we're fading into.  Okay to render on the next call.
		m_skipRender = false;
		doExtraRender = TRUE;
		tex =	W3DShaderManager::endRenderToTexture();
		return true;
	}

	tex=W3DShaderManager::getRenderTexture();

	DEBUG_ASSERTCRASH(tex, ("Require last rendered texture."));
	if (!tex) return false;
	if (!set(mode)) return false;

	RenderScreenTexturedVertex v[4];
	Real radius = 0.0f;

	Renderer::Bind_Texture_Raw(0, tex);	//previously rendered frame inside this texture
	if (mode == FM_VIEW_CROSSFADE_CIRCLE)
	{	Renderer::Bind_Texture_Raw(1, m_fadePatternTexture);
		//Use the current fade level to scale the mask texture, for other modes the texture
		//comes pre-scaled so doesn't require uv scaling.
		radius = (1.0f-m_curFadeValue)*2.0f;
		if (radius <= 0)
			radius = 0.01f;
		radius = 0.5f/radius;
	}

/*	Real radius = (1.0f-m_curFadeValue);
	if (radius <= 0)
		radius = 0.01f;
	radius = 25.0f-radius*24.75f;
*/
	W3DShaderManager::setViewportCorners(v, 0xffffffff);
	v[0].uv[1].u = 0.5f+radius;	v[0].uv[1].v = 0.5f+radius;
	v[1].uv[1].u = 0.5f+radius;	v[1].uv[1].v = 0.5f-radius;
	v[2].uv[1].u = 0.5f-radius;	v[2].uv[1].v = 0.5f+radius;
	v[3].uv[1].u = 0.5f-radius;	v[3].uv[1].v = 0.5f-radius;

	Renderer::Draw_Screen_Space_Strip(v, 4);

	reset();
	return true;
}

Int ScreenCrossFadeFilter::set(FilterModes mode)
{
	if (mode > FM_NULL_MODE)
	{
		//rendering a quad with redirected rendering surface
		VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
		Renderer::Set_Material(vmat);
		REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
		Renderer::Set_Shader(ShaderClass::_PresetAlphaShader);
		Renderer::Set_Texture(0,nullptr);
		Renderer::Set_Texture(1,nullptr);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		Renderer::Set_Texture_Address(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

		if (mode == FM_VIEW_CROSSFADE_CIRCLE)
		{
			//cross-fading using circle mask stored in stage 1
			Renderer::Set_Texture_Stage_Color_Args(1, RenderStageArg_Texture, RenderStageArg_Current);
			Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Modulate);
			Renderer::Set_Texture_Stage_Alpha_Args(1, RenderStageArg_Texture, RenderStageArg_Current);
			Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Modulate);
			Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);
			Renderer::Set_Texture_Address(1, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
			Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_None);
		}

		Renderer::Set_Depth_Compare(RenderCompare_Always);
		Renderer::Set_Depth_Write_Enable(false);

		return true;
	}
	return false;
}

void ScreenCrossFadeFilter::reset()
{
	Renderer::Set_Texture_Stage_Color_Op(1, RenderStageOp_Disable);
	Renderer::Set_Texture_Stage_Alpha_Op(1, RenderStageOp_Disable);
	Renderer::Bind_Texture_Raw(0, nullptr);	//previously rendered frame inside this texture
	Renderer::Invalidate_Cached_Render_States();
}

Int ScreenCrossFadeFilter::shutdown()
{
	REF_PTR_RELEASE(m_fadePatternTexture);

	return TRUE;
}

/*=========  ScreenMotionBlurFilter	=============================================================*/
///applies motion blur to viewport.

ScreenMotionBlurFilter screenMotionBlurFilter;

Coord3D ScreenMotionBlurFilter::m_zoomToPos;
Bool ScreenMotionBlurFilter::m_zoomToValid = false;

ScreenMotionBlurFilter::ScreenMotionBlurFilter():
m_decrement(false),
m_maxCount(0),
m_lastFrame(0),
m_skipRender(false)
{
}
Int ScreenMotionBlurFilter::init()
{
	if (!W3DShaderManager::canRenderToTexture()) {
		// Have to be able to render to texture.
		return false;
	}
	W3DFilters[FT_VIEW_MOTION_BLUR_FILTER]=this;
	return true;
}

Bool ScreenMotionBlurFilter::preRender(Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	skipRender = m_skipRender;
	W3DShaderManager::startRenderToTexture();
	return true;
}

Bool ScreenMotionBlurFilter::postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender)
{
	TextureClass *tex = W3DShaderManager::endRenderToTexture();
	DEBUG_ASSERTCRASH(tex, ("Require rendered texture."));
	if (!tex) return false;
	if (!set(mode)) return false;

	Bool continueEffect = true;
	RenderScreenTexturedVertex v[4];
	Renderer::Bind_Texture_Raw(0, tex);	//previously rendered frame inside this texture

	W3DShaderManager::setViewportCorners(v, 0xffffffff);

	if (m_additive) {
		Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_One);
	} else {
		Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);
	}
	Renderer::Set_Alpha_Blend_Enable(false);
	Renderer::Apply_Render_State_Changes();
	Coord2D center;
	center.x = 0.5f;
	center.y = 0.5f;
	Bool pan = false;
	if (mode>=FM_VIEW_MB_PAN_ALPHA) {
		Real len = sqrt(scrollDelta.x*scrollDelta.x + scrollDelta.y*scrollDelta.y);
		//center.x += 0.5f * (scrollDelta.x/len);
		center.y -= 0.5f; // * (scrollDelta.y/len);
		m_decrement = false;
		m_maxCount = (len*200*m_panFactor/(Real)DEFAULT_PAN_FACTOR);
		if (m_maxCount<m_panFactor/2)
			m_maxCount = m_panFactor/2;
		if (m_maxCount>m_panFactor)
			m_maxCount=m_panFactor;
		pan = true;
		m_priorDelta = scrollDelta;
	} else if (mode == FM_VIEW_MB_END_PAN_ALPHA) {
		Real len = sqrt(m_priorDelta.x*m_priorDelta.x + m_priorDelta.y*m_priorDelta.y);
		center.x += 0.5f * (m_priorDelta.x/len);
		center.y -= 0.5f * (m_priorDelta.y/len);
		m_decrement = false;
		m_maxCount--;
		if (m_maxCount<2) {
			continueEffect = false;
		}
		pan = true;
	}

	m_skipRender = false;
	if (!pan && m_lastFrame != TheGameLogic->getFrame()) {
		if (m_decrement) {
			m_maxCount-=COUNT_STEP;
			if (m_maxCount<1) {
				m_decrement = false;
				continueEffect = false;
			}	else {
				m_skipRender = true;
			}
		} else {
			m_maxCount+=COUNT_STEP;
			if (m_maxCount>=MAX_COUNT) {
				m_decrement = true;
				if (m_doZoomTo && m_zoomToValid) {
					TheTacticalView->lookAt(&m_zoomToPos);
				} else {
					continueEffect = false;
				}
			}	else {
				m_skipRender = true;
			}
		}
	}
	Int	 i, j;
	if (!pan) {
		for (i=0; i<4; i++) {
			Real factor = 1.0f - (m_maxCount/(Real)MAX_COUNT)*0.90f;
			factor = sqrt(factor);
			v[i].uv[0].u = ((v[i].uv[0].u-center.x)*factor) + center.x;
			v[i].uv[0].v = ((v[i].uv[0].v-center.y)*factor) + center.y;
		}
	}
	Renderer::Set_Texture_Stage_Alpha_Args(0, RenderStageArg_Current, RenderStageArg_Texture);
	Renderer::Set_Texture_Stage_Alpha_Op(0, RenderStageOp_SelectArg1);
	Renderer::Draw_Screen_Space_Strip(v, 4);
	Renderer::Set_Alpha_Blend_Enable(true);

	Renderer::Apply_Render_State_Changes();
	{
		Int limit = m_maxCount;
		if (m_maxCount>30) limit = 30;
		for (j=0; j<limit; j++) {
			for (i=0; i<4; i++) {
				Real factor = 0.99f;
				if (m_additive) factor = 0.98f;
				Int alpha = 0x15;
				if (m_additive) {
					alpha = 0x09;
					if (m_maxCount>limit) {
						alpha += (m_maxCount-limit)/5;
					}
					if (m_maxCount==MAX_COUNT) alpha += 60;
				}
				v[i].color = (alpha<<24)|0x00ffffff; //
				if (pan) {
					v[i].uv[0].u = ((v[i].uv[0].u-center.x)*(factor+.006)) + center.x;
					v[i].uv[0].v = ((v[i].uv[0].v-center.y)*factor) + center.y;
				} else {
					v[i].uv[0].u = ((v[i].uv[0].u-center.x)*factor) + center.x;
					v[i].uv[0].v = ((v[i].uv[0].v-center.y)*factor) + center.y;
				}
			}
			Renderer::Draw_Screen_Space_Strip(v, 4);

		}
	}
	m_lastFrame = TheGameLogic->getFrame();
	if (pan){
		m_skipRender = false;
	}
	reset();
	if (!continueEffect) {
		m_zoomToValid = false;
	}
	return continueEffect;
}

Bool ScreenMotionBlurFilter::setup(FilterModes mode)
{

	m_additive = false;

	if (mode == FM_VIEW_MB_IN_AND_OUT_SATURATE ||
			mode == FM_VIEW_MB_IN_SATURATE ||
			mode == FM_VIEW_MB_OUT_SATURATE) {
		m_additive = true;
	}

	m_doZoomTo = false;
	if (mode == FM_VIEW_MB_IN_AND_OUT_SATURATE ||
			mode == FM_VIEW_MB_IN_AND_OUT_ALPHA ) {
		m_doZoomTo = true;
	}
	if (mode >= FM_VIEW_MB_PAN_ALPHA)	{
		m_panFactor = (int)mode - FM_VIEW_MB_PAN_ALPHA;
		if (m_panFactor<1) m_panFactor = DEFAULT_PAN_FACTOR;
	}
	m_skipRender = false;
	if (mode != FM_VIEW_MB_END_PAN_ALPHA)
		m_maxCount = 0;
	m_decrement = false;
	m_skipRender = false;
	switch (mode) {
		case FM_VIEW_MB_OUT_SATURATE:
		case FM_VIEW_MB_OUT_ALPHA:
			m_maxCount = MAX_COUNT;
			m_decrement = TRUE;
			break;
	}
	return true;
}

Int ScreenMotionBlurFilter::set(FilterModes mode)
{
	if (mode > FM_NULL_MODE)
	{
		//rendering a quad with redirected rendering surface motion blurred

		VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
		Renderer::Set_Material(vmat);
		REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
		Renderer::Set_Shader(ShaderClass::_PresetOpaqueShader);
		Renderer::Set_Texture(0,nullptr);
		Renderer::Set_Texture(1,nullptr);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		Renderer::Set_Depth_Compare(RenderCompare_Always);
		Renderer::Set_Depth_Write_Enable(false);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices
	}
	return TRUE;
}

void ScreenMotionBlurFilter::reset()
{
	Renderer::Bind_Texture_Raw(0, nullptr);	//previously rendered frame inside this texture
	Renderer::Invalidate_Cached_Render_States();
}

Int ScreenMotionBlurFilter::shutdown()
{
	return TRUE;
}

///Mask layer rendering shader
MaskTextureShader maskTextureShader;

Int MaskTextureShader::init()
{
	W3DShaders[W3DShaderManager::ST_MASK_TEXTURE]=&maskTextureShader;
	W3DShadersPassCount[W3DShaderManager::ST_MASK_TEXTURE]=1;

	return TRUE;
}

Int MaskTextureShader::set(Int pass)
{
	Real fadeLevel=ScreenCrossFadeFilter::getCurrentFadeValue();

	//Use the current fade level to scale the mask texture
	Real radius = (1.0f-fadeLevel)*2.0f;
	if (radius <= 0)
		radius = 0.01f;
	radius = 0.5f/radius;

	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
	Renderer::Set_Material(vmat);
	REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.

	//For now we're always going to project the texture coming from the crossfade effect
	Renderer::Set_Texture(0, ScreenCrossFadeFilter::getCurrentMaskTexture());
	ShaderClass shader=ShaderClass::_PresetOpaqueShader;
	shader.Set_Primary_Gradient(ShaderClass::GRADIENT_DISABLE);
	Renderer::Set_Shader(shader);
	Renderer::Apply_Render_State_Changes();

	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_CameraSpacePosition);
	Renderer::Set_Texture_Transform_Count(0, 2);

	Coord3D centerPos;
	centerPos.zero();

	//Find center of projection (this should be returned from some other filter, etc. but
	//for now assume terrain location at center of screen.
	if (TheTacticalView)
	{	Int xpos,ypos;

		TheTacticalView->getOrigin(&xpos,&ypos);

		ICoord2D screenPos;
		screenPos.x=(Real)TheTacticalView->getWidth()*0.5f;
		screenPos.y=(Real)TheTacticalView->getHeight()*0.5f;
		TheTacticalView->screenToTerrain(&screenPos,&centerPos);
	}

	Real worldTexelWidth=(1.0f-fadeLevel)*25.0f;	//9 worked well for circle but weird shape requires more stretch to cover.

	///@todo: Fix this to work with non 128x128 textures.
	if (worldTexelWidth != 0)
	{
		//shift coordinates so center of projection falls at uv 0.5,0.5
		const Real scale = 1.0f/(worldTexelWidth*128.0f);
		Renderer::Set_Texture_Transform(0, W3DGetGroundTextureTransform(scale, 0.5f-centerPos.x*scale, 0.5f-centerPos.y*scale));
	}
	else
	{
		//scaling by 0 will set uv coordinates to 0,0
		Renderer::Set_Texture_Transform(0, W3DGetGroundTextureTransform(0.0f, 0.0f, 0.0f));
	}

	return TRUE;
}

void MaskTextureShader::reset()
{
	Renderer::Set_Texture(0,nullptr);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
	Renderer::Set_Texture_Transform_Count(0, 0);
}

void W3DShaderManager::initFilters()
{
	if (!screenDefaultFilter.init())
		return;	// Every filter needs the texture.

	screenBWFilter.init();
	screenMotionBlurFilter.init();
	screenCrossFadeFilter.init();
}

void W3DShaderManager::shutdownFilters()
{
	REF_PTR_RELEASE(m_renderTexture);
	m_currentFilter = FT_NULL_FILTER;

	for (Int i=0; i < FT_MAX; i++)
	{
		if (W3DFilters[i])
		{
			W3DFilters[i]->shutdown();
		}
	}
}

// W3DShaderManager::filterPreRender =======================================================
/** Call to view filter shaders before rendering starts.
 */
//=============================================================================
Bool W3DShaderManager::filterPreRender(FilterTypes filter, Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	if (W3DFilters[filter])
	{	Bool result=W3DFilters[filter]->preRender(skipRender,scenePassMode);
		if (result)
			m_currentFilter = filter;
		return result;
	}
	return FALSE;
}

// W3DShaderManager::filterPostRender =======================================================
/** Call to view filter shaders after rendering is complete.
 */
//=============================================================================
Bool W3DShaderManager::filterPostRender(FilterTypes filter, FilterModes mode, Coord2D &scrollDelta, Bool &doExtraRender)
{
	if (W3DFilters[filter])
		return W3DFilters[filter]->postRender(mode, scrollDelta,doExtraRender);

	m_currentFilter = FT_NULL_FILTER;
	return FALSE;
}

// W3DShaderManager::filterPostRender =======================================================
/** Call to view filter shaders after rendering is complete.
 */
//=============================================================================
Bool W3DShaderManager::filterSetup(FilterTypes filter, FilterModes mode)
{
	if (W3DFilters[filter])
		return W3DFilters[filter]->setup(mode);
	return FALSE;
}

/*Draws 2 triangles covering the viewport given the current render states*/
void W3DShaderManager::drawViewport(Int color)
{
	RenderScreenTexturedVertex v[4];
	W3DShaderManager::setViewportCorners(v, color);
	Renderer::Draw_Screen_Space_Strip(v, 4);
}

// W3DShaderManager::startRenderToTexture =======================================================
/** Starts rendering to a texture.
 */
//=============================================================================
void W3DShaderManager::startRenderToTexture()
{
	DEBUG_ASSERTCRASH(!m_renderingToTexture, ("Already rendering to texture - cannot nest calls."));

	if (m_renderingToTexture || m_renderTexture==nullptr) return;

	// TheSuperHackers @bugfix If setting the target fails (e.g. due to MSAA forced by driver
	// profile causing a depth buffer mismatch that D3DSURFACE_DESC doesn't report), permanently
	// disable RTT to prevent repeated failures and accidental backbuffer clears.
	if (!Renderer::Set_Screen_Render_Target(m_renderTexture))
	{
		// Permanently disable RTT
		REF_PTR_RELEASE(m_renderTexture);
		return;
	}

	m_renderingToTexture = true;
	if (TheGlobalData->m_showSoftWaterEdge)
	{
		//Soft water edges use frame buffer destination alpha so we must clear it to a known value.
		if (m_currentFilter == FT_VIEW_MOTION_BLUR_FILTER || m_currentFilter == FT_VIEW_CROSSFADE)
		{
			//these filters rely on the previous frame being visible so we must be careful about clearing
			//frame buffer.  Only clear the alpha channel
			Renderer::Set_Color_Write_Mask(RenderColorWrite_Alpha);	//only clear alpha
			ShaderClass shader=ShaderClass::_PresetOpaqueSolidShader;
			shader.Set_Depth_Compare(ShaderClass::PASS_ALWAYS);
			shader.Set_Depth_Mask(ShaderClass::DEPTH_WRITE_DISABLE);
			Renderer::Set_Shader(shader);

			VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
			Renderer::Set_Material(vmat);
			REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.

			drawViewport(0x00ffffff | (((Int)(TheWaterTransparency->m_minWaterOpacity*255.0f)) <<24));
			Renderer::Set_Color_Write_Mask(RenderColorWrite_RGB);	//disable writes to alpha
		}
		else	//normal clear that overwrites everything.
			Renderer::Clear(true, false, Vector3( 0.0f, 0.0f, 0.0f ), TheWaterTransparency->m_minWaterOpacity);
	}
}

// W3DShaderManager::startRenderToTexture =======================================================
/** Ends rendering to a texture.
 */
//=============================================================================
TextureClass *W3DShaderManager::endRenderToTexture()
{
	DEBUG_ASSERTCRASH(m_renderingToTexture, ("Not rendering to texture."));
	if (!m_renderingToTexture) return nullptr;
	const Bool success = Renderer::Set_Screen_Render_Target(nullptr);	//restore original render target
	DEBUG_ASSERTCRASH(success, ("Set target failed unexpectedly."));
	if (success)
	{
		//assume render target texture will be in stage 0.  Most hardware has "conditional" support for
		//non-power-of-2 textures so we must force some required states:
		Renderer::Set_Texture_Address(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_None);

		m_renderingToTexture = false;
	}
	return m_renderTexture;
}

/**Returns texture containing the image that was last rendered using any of the effects requiring render target
textures.  Used mostly for cross-fading effects that need an unmodified version of the view before the effect
was applied.  NOTE: This texture does not survive device reset.. so quit effect on reset!*/
TextureClass *W3DShaderManager::getRenderTexture()
{
	return m_renderTexture;
}
