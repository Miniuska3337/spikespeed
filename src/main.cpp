#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCScheduler.hpp>

using namespace geode::prelude;

namespace {
    int steps = 0;            // 1 krok = 0.02x
    bool jumping = false;     // trwa skok
    bool passedSpike = false; // w tym skoku przeskoczono kolec
    float lastX = 0.f;
    std::vector<GameObject*> spikes;
    std::unordered_set<GameObject*> counted;
    CCLabelBMFont* label = nullptr;

    float speed() {
        return 1.f + steps * 0.02f;
    }

    void addSteps(int n) {
        steps = std::clamp(steps + n, -45, 100); // od 0.10x do 3.00x
    }

    void setPitch(float value) {
        auto audio = FMODAudioEngine::sharedEngine();
        if (audio->m_backgroundMusicChannel) {
            audio->m_backgroundMusicChannel->setPitch(value);
        }
    }

    // koniec skoku: bez kolca odejmujemy 0.02x
    void finishJump() {
        if (jumping && !passedSpike) addSteps(-1);
        jumping = false;
        passedSpike = false;
    }

    void resetState() {
        steps = 0;
        jumping = false;
        passedSpike = false;
        counted.clear();
    }
}

class $modify(PlayerObject) {
    void incrementJumps() {
        PlayerObject::incrementJumps();
        auto pl = PlayLayer::get();
        if (!pl || this != pl->m_player1) return;
        finishJump();
        jumping = true;
        lastX = this->getPositionX();
    }
};

class $modify(PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        spikes.clear();
        resetState();
        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            bool hazard = obj->m_objectType == GameObjectType::Hazard
                || obj->m_objectType == GameObjectType::AnimatedHazard;
            // promień > 0 mają piły, więc je pomijamy
            if (hazard && obj->m_objectRadius <= 0.f) spikes.push_back(obj);
        }

        label = CCLabelBMFont::create("Speed: 1.00x", "bigFont.fnt");
        label->setAnchorPoint({0.f, 0.f});
        label->setPosition({5.f, 5.f});
        label->setScale(0.4f);
        m_uiLayer->addChild(label, 1000);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto player = m_player1;
        if (!player || player->m_isDead) return;

        float x = player->getPositionX();
        float y = player->getPositionY();

        if (jumping) {
            float left = std::min(lastX, x);
            float right = std::max(lastX, x);
            for (auto spike : spikes) {
                float sx = spike->getPositionX();
                if (sx <= left || sx > right || counted.contains(spike)) continue;

                // kolec musi być pod graczem (nad nim przy odwróconej grawitacji)
                float gap = y - spike->getPositionY();
                if (player->m_isUpsideDown) gap = -gap;
                if (gap > 0.f && gap < 150.f) {
                    counted.insert(spike);
                    passedSpike = true;
                    addSteps(1);
                }
            }
            if (player->m_isOnGround) finishJump();
        }
        lastX = x;

        if (label) {
            label->setString(fmt::format("Speed: {:.2f}x", speed()).c_str());
        }
        setPitch(speed());
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        resetState();
        if (m_player1) lastX = m_player1->getPositionX();
        if (label) label->setString("Speed: 1.00x");
        setPitch(1.f);
    }

    void onQuit() {
        resetState();
        spikes.clear();
        label = nullptr;
        setPitch(1.f);
        PlayLayer::onQuit();
    }
};

class $modify(CCScheduler) {
    void update(float dt) {
        auto pl = PlayLayer::get();
        if (pl && !pl->m_isPaused) dt *= speed();
        CCScheduler::update(dt);
    }
};
