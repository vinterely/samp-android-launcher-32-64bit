#include "../main.h"
#include "imguiwrapper.h"
#include <new>
#include <atomic>
#include <cmath>
#include "uisettings.h"

#include "../game/game.h"
#include "../net/netgame.h"

// voice
#include "../voice_new/MicroIcon.h"
#include "../voice_new/SpeakerList.h"
#include "../voice_new/include/util/Render.h"


extern UI* pUI;
extern CNetGame* pNetGame;


ImGuiWrapper::ImGuiWrapper(const ImVec2& display_size, const std::string& font_path)
{
	m_displaySize = display_size;
	m_renderer = 0;
	m_fontRaster = nullptr;
	m_fontPath = font_path;

	m_vertexBuffer = nullptr;
	m_vertexBufferSize = 10000;
}

ImGuiWrapper::~ImGuiWrapper()
{
	shutdown();
}

bool ImGuiWrapper::initialize()
{
	Log::traceLastFunc("ImGuiWrapper::initialize");

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = m_displaySize;
	io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

	Log::addParameter("Loading font: %s", m_fontPath.c_str());
	ImFontConfig fontCfg;
	fontCfg.GlyphExtraSpacing.x = UISettings::outlineSize();

	static const ImWchar ranges[] =
    {
        0x0020, 0x00FF, // Basic Latin + Latin Supplement
        0x0400, 0x04FF, // Cyrillic + Cyrillic Supplement
        0x0600, 0x06FF, // Arabic / Persian
		0x0E00, 0x0E7F, // Thai
        0x25A0, 0x25FF, // Geometric shapes
        0x2DE0, 0x2DFF, // Cyrillic Extended-A
        0xA640, 0xA69F, // Cyrillic Extended-B
        0xFB50, 0xFDFF, // Arabic Presentation Forms-A
        0xFE70, 0xFEFF, // Arabic Presentation Forms-B
        0xF020, 0xF0FF,
		0
    };
	
	ImFont* font = io.Fonts->AddFontFromFileTTF(m_fontPath.c_str(),
		UISettings::fontSize(), &fontCfg, ranges);

	if (font == nullptr)
	{
		Log::addParameter("font", font);
		return false;
	}

	if (!createFontTexture()) return false;

	m_renderer = new ImGuiRenderer(ImGui::GetBackgroundDrawList(), font);

	// voice 
	for (const auto& deviceInitCallback : Render::deviceInitCallbacks) {
		if (deviceInitCallback != nullptr) {
			deviceInitCallback();
		}
	}

	return true;
}

void ImGuiWrapper::render()
{
	ImGui::NewFrame();
    if (pUI && pUI->voicebutton()) pUI->voicebutton()->applyLayout(ImGui::GetIO().DisplaySize);


	// voice
	if (pNetGame && pUI) {

        if ((pUI->dialog() && pUI->dialog()->visible()) ||
            (pUI->playertablist() && pUI->playertablist()->visible()) ||
            (pNetGame && pNetGame->GetTextDrawPool() && pNetGame->GetTextDrawPool()->GetState())) {
			SpeakerList::Hide();
			MicroIcon::Hide();
		}
		else if (MicroIcon::hasShowed) {
			SpeakerList::Show();
			MicroIcon::Show();
		}

		for (const auto& renderCallback : Render::renderCallbacks) {
			if (renderCallback != nullptr) {
				renderCallback();
			}
		}
	}

	if (pUI) {
		pUI->renderKeys();
	}

	drawList();
	ImGui::EndFrame();
	ImGui::Render();
	renderDrawData(ImGui::GetDrawData());
}

void ImGuiWrapper::shutdown()
{
	Log::traceLastFunc("ImGuiWrapper::shutdown");

	// voice
	for (const auto& deviceFreeCallback : Render::deviceFreeCallbacks) {
		if (deviceFreeCallback != nullptr) {
			deviceFreeCallback();
		}
	}

    destroyFontTexture();
    delete[] m_vertexBuffer;
    m_vertexBuffer = nullptr;
    delete m_renderer;
    m_renderer = nullptr;
}

void ImGuiWrapper::setupRenderState(ImDrawData* draw_data)
{
	RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)0);
	RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)0);
	RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void*)1);
	RwRenderStateSet(rwRENDERSTATESRCBLEND, (void*)rwBLENDSRCALPHA);
	RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void*)rwBLENDINVSRCALPHA);
	RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void*)0);
	RwRenderStateSet(rwRENDERSTATECULLMODE, (void*)rwCULLMODECULLNONE);
	RwRenderStateSet(rwRENDERSTATEBORDERCOLOR, (void*)0);
	RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void*)rwALPHATESTFUNCTIONGREATER);
	RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void*)2);
	RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void*)rwFILTERLINEAR);
	RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void*)rwTEXTUREADDRESSCLAMP);

}

void ImGuiWrapper::checkVertexBuffer(ImDrawData* draw_data)
{
	if (m_vertexBuffer == nullptr || m_vertexBufferSize < draw_data->TotalVtxCount)
	{
		Log::traceLastFunc("ImGuiWrapper::checkVertexBuffer");

		if (m_vertexBuffer)
		{
			delete[] m_vertexBuffer;
			m_vertexBuffer = nullptr;
		}

		m_vertexBufferSize = draw_data->TotalVtxCount + 10000;
		m_vertexBuffer = new (std::nothrow) RwIm2DVertex[m_vertexBufferSize];
		if (!m_vertexBuffer)
		{
			Log::addParameter("Buffer allocation error. Size", m_vertexBufferSize);
			return;
		}

		Log::addParameter("Vertex buffer reallocated. Size", m_vertexBufferSize);
	}

}

#include "../game/sprite2d.h"
void ImGuiWrapper::renderDrawData(ImDrawData* draw_data)
{
	const RwReal nearScreenZ = CSprite2d::NearScreenZ;
	const RwReal recipNearClip = CSprite2d::RecipNearClip;

	checkVertexBuffer(draw_data);
    if (!m_vertexBuffer) return;
	setupRenderState(draw_data);

	RwIm2DVertex* vtx_dst = m_vertexBuffer;
	int vtx_offset = 0;

	for (int n = 0; n < draw_data->CmdListsCount; n++)
	{
		const ImDrawList* cmd_list = draw_data->CmdLists[n];
		const ImDrawVert* vtx_src = cmd_list->VtxBuffer.Data;
		const ImDrawIdx* idx_src = cmd_list->IdxBuffer.Data;

		for (int i = 0; i < cmd_list->VtxBuffer.Size; i++)
		{
			RwIm2DVertexSetScreenX(vtx_dst, vtx_src->pos.x);
			RwIm2DVertexSetScreenY(vtx_dst, vtx_src->pos.y);
			RwIm2DVertexSetScreenZ(vtx_dst, nearScreenZ);
			RwIm2DVertexSetRecipCameraZ(vtx_dst, recipNearClip);
			vtx_dst->emissiveColor = vtx_src->col;
			RwIm2DVertexSetU(vtx_dst, vtx_src->uv.x, recipCameraZ);
			RwIm2DVertexSetV(vtx_dst, vtx_src->uv.y, recipCameraZ);

			vtx_dst++;
			vtx_src++;
		}

		const ImDrawIdx* idx_buffer = cmd_list->IdxBuffer.Data;
		for (int cmd_i = 0; cmd_i < cmd_list->CmdBuffer.Size; cmd_i++)
		{
			const ImDrawCmd* pcmd = &cmd_list->CmdBuffer[cmd_i];
			if (pcmd->UserCallback)
			{
				pcmd->UserCallback(cmd_list, pcmd);
			}
			else
			{
				ImVec4 clip_rect;
				clip_rect.x = pcmd->ClipRect.x;
				clip_rect.y = pcmd->ClipRect.w;
				clip_rect.z = pcmd->ClipRect.z;
				clip_rect.w = pcmd->ClipRect.y;
				SetScissorRect((void*)&clip_rect);

				RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void*)pcmd->TextureId);
				RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST,
					&m_vertexBuffer[vtx_offset], (RwInt32)cmd_list->VtxBuffer.Size,
					(RwImVertexIndex*)idx_buffer, pcmd->ElemCount);
				RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void*)0);

				clip_rect = { 0.0f, 0.0f, 0.0f, 0.0f };
				SetScissorRect((void*)&clip_rect);
			}

			idx_buffer += pcmd->ElemCount;
		}
		vtx_offset += cmd_list->VtxBuffer.Size;
	}

}

namespace {
    // One coherent snapshot crosses from the Java UI thread to the render thread.
    // 11 bits per design coordinate, 9 bits for the percentage.
    std::atomic<uint32_t> voiceLayout{1500u | (405u << 11) | (100u << 22)};
}

extern "C" JNIEXPORT void JNICALL Java_com_glory_game_ui_Hud_setNativeVoiceLayout(
    JNIEnv*, jobject, jfloat x, jfloat y, jfloat scale)
{
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(scale)) return;
    const auto px = uint32_t(ImClamp(x, 0.f, 1920.f) + 0.5f);
    const auto py = uint32_t(ImClamp(y, 0.f, 1080.f) + 0.5f);
    const auto percent = uint32_t(ImClamp(scale, 20.f, 300.f) + 0.5f);
    voiceLayout.store(px | (py << 11) | (percent << 22), std::memory_order_relaxed);
}

void VoiceButton::applyLayout(const ImVec2& screen)
{
    if (screen.x <= 0 || screen.y <= 0) return;
    const uint32_t layout = voiceLayout.load(std::memory_order_relaxed);
    const float base = ImMax(52.f, screen.y * 0.10f);
    const float side = ImMin(ImMin(screen.x, screen.y), base * (layout >> 22) / 100.f);
    const float x = ImMin(screen.x - side, (layout & 2047u) * screen.x / 1920.f);
    const float y = ImMin(screen.y - side, ((layout >> 11) & 2047u) * screen.y / 1080.f);
    if (size().x != side || size().y != side) setFixedSize(ImVec2(side, side));
    if (position().x != x || position().y != y) setPosition(ImVec2(x, y));
}

bool DrawVoiceIcon(ImVec2 a, ImVec2 b, MicState state)
{
    const float r = ImMin(b.x - a.x, b.y - a.y) * 0.5f;
    if (r <= 0) return false;
    auto* list = ImGui::GetBackgroundDrawList();
    const ImVec2 c = (a + b) * 0.5f;
    const bool live = state == MicState::Transmitting;
    const ImU32 bg = live ? IM_COL32(13,158,103,238) : IM_COL32(18,23,30,190);
    const ImU32 fg = state == MicState::Unavailable ? IM_COL32(162,169,179,220) : IM_COL32_WHITE;
    const float stroke = ImMax(1.f, r * 0.088f);
    list->AddCircleFilled(c, r, bg, 40);
    list->AddRectFilled(c + ImVec2(-0.2f*r, -0.62f*r), c + ImVec2(0.2f*r, 0.13f*r), fg, 0.2f*r);
    list->PathArcTo(c + ImVec2(0,-0.05f*r), 0.39f*r, 0.f, IM_PI, 18);
    list->PathStroke(fg, false, stroke);
    list->AddLine(c + ImVec2(0,0.32f*r), c + ImVec2(0,0.59f*r), fg, stroke);
    list->AddLine(c + ImVec2(-0.21f*r,0.58f*r), c + ImVec2(0.21f*r,0.58f*r), fg, stroke);
    if (!live) {
        const ImVec2 slash(0.55f*r, 0.55f*r);
        list->AddLine(c-slash, c+slash, IM_COL32(18,23,30,255), stroke*2.7f);
        list->AddLine(c-slash, c+slash, fg, stroke*1.25f);
    }
    return true;
}

bool ImGuiWrapper::createFontTexture()
{
    auto* atlas = ImGui::GetIO().Fonts;
    unsigned char* pixels = nullptr;
    int width, height, bpp;
    atlas->GetTexDataAsRGBA32(&pixels, &width, &height, &bpp);
    if (!pixels || bpp != 4 || width <= 0 || height <= 0) return false;
    RwImage* img = RwImageCreate(width, height, 32);
    if (!img) return false;
    if (!RwImageAllocatePixels(img) || !img->cpPixels || img->stride < width * 4) {
        RwImageDestroy(img);
        return false;
    }
    for (int y = 0; y < height; ++y)
        memcpy(img->cpPixels + y * img->stride, pixels + y * width * 4, width * 4);

    RwInt32 w, h, depth, flags;
    if (RwImageFindRasterFormat(img, rwRASTERTYPETEXTURE, &w, &h, &depth, &flags))
        m_fontRaster = RwRasterCreate(w, h, depth, flags);
    if (m_fontRaster && !RwRasterSetFromImage(m_fontRaster, img)) {
        RwRasterDestroy(m_fontRaster);
        m_fontRaster = nullptr;
    }
    RwImageDestroy(img);
    atlas->TexID = (ImTextureID)m_fontRaster;
    return m_fontRaster != nullptr;
}

void ImGuiWrapper::destroyFontTexture()
{
	if (m_fontRaster)
	{
		ImGuiIO& io = ImGui::GetIO();
		RwRasterDestroy(m_fontRaster);
		m_fontRaster = nullptr;
		io.Fonts->TexID = (ImTextureID)0;
	}

}