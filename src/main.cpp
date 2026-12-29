#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/CCMouseDispatcher.hpp>

using namespace geode::prelude;

namespace {
    bool s_isPaused = false;
    bool s_isPanning = false;
    bool s_uiHidden = false;
    float s_zoom = 1.0f;
    CCPoint s_panOffset = {0.f, 0.f};
    CCPoint s_lastMousePos = {0.f, 0.f};

    void resetView(PlayLayer* pl) {
        s_zoom = 1.0f;
        s_panOffset = {0.f, 0.f};
        s_uiHidden = false;
        if (pl) {
            pl->setScale(1.0f);
            pl->setPosition({0.f, 0.f});
        }
    }

    void applyTransform(PlayLayer* pl) {
        if (!pl) return;
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        pl->setAnchorPoint({0.5f, 0.5f});
        pl->setIgnoreAnchorPointForPosition(false);
        pl->setScale(s_zoom);
        pl->setPosition((winSize / 2.f) + s_panOffset);
    }
}

class $modify(ZoomPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        s_isPaused = true;
        s_uiHidden = false;

        this->addEventListener<KeybindSettingPressedEventV3>(
            [this](KeybindSettingPressedEventV3* event, bool down) {
                if (!down || !s_isPaused) return ListenerResult::Propagate;
                s_uiHidden = !s_uiHidden;
                for (auto* child : CCArrayExt<CCNode*>(this->getChildren())) {
                    child->setVisible(!s_uiHidden);
                }
                this->setOpacity(s_uiHidden ? 0 : 75);
                return ListenerResult::Stop;
            },
            Mod::get()->getSetting("toggle-pause-ui")
        );
    }

    void onResume(CCObject* sender) {
        s_isPaused = false;
        resetView(PlayLayer::get());
        PauseLayer::onResume(sender);
    }

    void onRestart(CCObject* sender) {
        s_isPaused = false;
        resetView(PlayLayer::get());
        PauseLayer::onRestart(sender);
    }

    void onRestartFull(CCObject* sender) {
        s_isPaused = false;
        resetView(PlayLayer::get());
        PauseLayer::onRestartFull(sender);
    }

    void onQuit(CCObject* sender) {
        s_isPaused = false;
        resetView(PlayLayer::get());
        PauseLayer::onQuit(sender);
    }
};

class $modify(ZoomMouseDispatcher, CCMouseDispatcher) {
    bool dispatchScrollMSG(float y, float x) {
        if (s_isPaused && PlayLayer::get()) {
            float speed = Mod::get()->getSettingValue<double>("zoom-speed");
            float factor = (y < 0) ? (1.0f + speed) : (1.0f / (1.0f + speed));
            s_zoom = std::clamp(s_zoom * factor, 0.2f, 25.0f);
            applyTransform(PlayLayer::get());
            return true;
        }
        return CCMouseDispatcher::dispatchScrollMSG(y, x);
    }
};

$execute {
    // Middle-click drag panning via mouse events
    new EventListener<EventFilter<MouseEvent>>(+[](MouseEvent* event) {
        if (!s_isPaused || !PlayLayer::get()) return ListenerResult::Propagate;

        if (event->button == MouseButton::Middle) {
            s_isPanning = event->down;
            s_lastMousePos = getMousePos();
            return ListenerResult::Stop;
        }
        return ListenerResult::Propagate;
    });

    new EventListener<EventFilter<MouseMoveEvent>>(+[](MouseMoveEvent* event) {
        if (s_isPaused && s_isPanning && PlayLayer::get()) {
            CCPoint current = getMousePos();
            s_panOffset += (current - s_lastMousePos);
            s_lastMousePos = current;
            applyTransform(PlayLayer::get());
        }
        return ListenerResult::Propagate;
    });
}
