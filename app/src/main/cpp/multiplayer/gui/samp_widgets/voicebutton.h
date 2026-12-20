#pragma once
#include "../../game/game.h"
#include "../../game/util.h"
#include "../../main.h"
#include "../../settings.h"
#include "util/CUtil.h"

extern CSettings* pSettings;

// The same vector glyph is used for local and remote voice indicators.
enum class MicState { Unavailable, Ready, Transmitting };
bool DrawVoiceIcon(ImVec2 a, ImVec2 b, MicState state);

class VoiceButton : public Button
{
public:
    VoiceButton() : Button("TALK", UISettings::fontSize() / 2) {}

    void draw(ImGuiRenderer* renderer) override {
        if (!pSettings || !pSettings->Get().bVoiceChatEnable) return;
        if (!DrawVoiceIcon(absolutePosition(), absolutePosition() + size(), state))
            Button::draw(renderer);
    }

    // The game touch hook owns pointer capture. Generic widget releases must
    // never turn off the microphone when another finger is moving the player.
    void touchPopEvent() override {}
    void touchPushEvent() override {}
    void toggle() { setRecording(!requested); }
    void setRecording(bool enabled) { requested = enabled && state != MicState::Unavailable; }
    bool recording() const { return requested; }
    void setState(MicState next) {
        state = next;
        if (next == MicState::Unavailable) requested = false;
    }
    void applyLayout(const ImVec2& screen);

private:
    bool requested = false;
    MicState state = MicState::Unavailable;
};
