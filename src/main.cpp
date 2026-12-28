#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/loader/SettingV3.hpp>

using namespace geode::prelude;

struct Broken {
    GameObject* obj;
    bool disabled, disabled2, groupDisabled;
};

class $modify(SwordLayer, PlayLayer) {
    struct Fields {
        CCDrawNode* sword = nullptr;
        double attackUntil = 0.0;
        bool secondPlayer = false;
        float attackY = 0.f;
        std::vector<Broken> broken;
    };

    static void box(CCDrawNode* n, float x1, float y1, float x2, float y2, ccColor4F c) {
        CCPoint p[4] = { ccp(x1, y1), ccp(x2, y1), ccp(x2, y2), ccp(x1, y2) };
        n->drawPolygon(p, 4, c, 0.f, c);
    }

    void shatter(GameObject* obj, bool hazard) {
        auto parent = m_player1->getParent();
        auto rect = obj->getObjectRect();
        ccColor4F color = hazard ? ccColor4F{ 0.9f, 0.3f, 0.25f, 1.f }
                                 : ccColor4F{ 0.75f, 0.75f, 0.8f, 1.f };
        for (int i = 0; i < 6; i++) {
            auto piece = CCDrawNode::create();
            box(piece, -4, -4, 4, 4, color);
            piece->setPosition(ccp(rect.getMidX(), rect.getMidY()));
            parent->addChild(piece, 999);
            auto fly = CCMoveBy::create(0.35f, ccp((i % 3 - 1) * 35.f, i < 3 ? 40.f : -30.f));
            auto spin = CCRotateBy::create(0.35f, (i % 2 ? 360.f : -360.f));
            auto shrink = CCScaleTo::create(0.35f, 0.f);
            auto move = CCSpawn::createWithTwoActions(fly, spin);
            auto all = CCSpawn::createWithTwoActions(move, shrink);
            piece->runAction(CCSequence::createWithTwoActions(all, CCRemoveSelf::create()));
        }
    }

    // plays the player's own file if picked, otherwise the fallback
    static void playSound(std::string const& customKey, std::string fallback) {
        auto custom = Mod::get()->getSettingValue<std::filesystem::path>(customKey);
        std::error_code ec;
        if (!custom.empty() && std::filesystem::is_regular_file(custom, ec)) {
            fallback = utils::string::pathToString(custom);
        }
        if (fallback.empty() || fallback == "none") return;
        auto volume = static_cast<float>(Mod::get()->getSettingValue<double>("sound-volume"));
        FMODAudioEngine::sharedEngine()->playEffect(fallback, 1.f, 0.f, volume);
    }

    void attack(bool isPlayer1) {
        m_fields->secondPlayer = !isPlayer1;
        m_fields->attackUntil = m_gameState.m_levelTime + 0.2;

        auto player = isPlayer1 ? m_player1 : m_player2;
        if (!player) return;
        // remember the height before the jump starts
        m_fields->attackY = player->getPosition().y;
        playSound("swing-file", utils::string::pathToString(Mod::get()->getResourcesDir() / "swing.wav"));
        this->breakInRange();
    }

    void breakInRange() {
        auto player = m_fields->secondPlayer ? m_player2 : m_player1;
        if (!player || !m_objects) return;
        float dir = player->m_isGoingLeft ? -1.f : 1.f;
        auto pos = player->getPosition();
        // 2 blocks forward (1 block = 30 units)
        float left = dir > 0 ? pos.x : pos.x - 90.f;
        CCRect level(left, m_fields->attackY - 12.f, 90.f, 24.f); // where you tapped
        CCRect current(left, pos.y - 12.f, 90.f, 24.f);           // where you are now

        bool brokeSomething = false;
        int effects = 0;
        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            if (!obj || obj->m_isDisabled) continue;
            auto t = obj->m_objectType;
            int id = obj->m_objectID;
            // keep triggers, start positions and other invisible controls
            bool speedPortal = (id >= 200 && id <= 203) || id == 1334;
            if (obj->m_isTrigger || id == 31) continue;
            if (t == GameObjectType::Modifier && !speedPortal) continue;
            auto rect = obj->getObjectRect();
            if (!level.intersectsRect(rect) && !current.intersectsRect(rect)) continue;

            m_fields->broken.push_back({ obj, obj->m_isDisabled, obj->m_isDisabled2, obj->m_isGroupDisabled });
            obj->m_isDisabled = true;
            obj->m_isDisabled2 = true;
            obj->m_isGroupDisabled = true;

            bool hazard = t == GameObjectType::Hazard || t == GameObjectType::AnimatedHazard;
            if (effects++ < 8) this->shatter(obj, hazard);
            brokeSomething = true;
        }
        if (brokeSomething) {
            playSound("break-file", Mod::get()->getSettingValue<std::string>("break-sound"));
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!m_player1 || !m_player1->getParent()) return;

        auto& sword = m_fields->sword;
        if (!sword) {
            sword = CCDrawNode::create();
            ccColor4F copper = { 0.80f, 0.45f, 0.22f, 1.f };
            ccColor4F light = { 0.95f, 0.65f, 0.40f, 1.f };
            ccColor4F dark = { 0.45f, 0.22f, 0.10f, 1.f };
            box(sword, 0, -2, 6, 2, dark);     // handle
            box(sword, 6, -7, 9, 7, copper);   // guard
            box(sword, 9, -3, 24, 3, copper);  // blade
            box(sword, 9, 0, 24, 3, light);    // shine
            box(sword, 24, -2, 28, 2, light);  // tip
            m_player1->getParent()->addChild(sword, 1000);
        }

        bool attacking = m_gameState.m_levelTime < m_fields->attackUntil;
        if (attacking) this->breakInRange();

        float dir = m_player1->m_isGoingLeft ? -1.f : 1.f;
        float thrust = attacking ? 24.f : 8.f;
        sword->setPosition(m_player1->getPosition() + ccp(dir * thrust, -2.f));
        sword->setScaleX(dir);

        for (auto& b : m_fields->broken) b.obj->setOpacity(0);
    }

    void resetLevel() {
        for (auto& b : m_fields->broken) {
            b.obj->m_isDisabled = b.disabled;
            b.obj->m_isDisabled2 = b.disabled2;
            b.obj->m_isGroupDisabled = b.groupDisabled;
            b.obj->setOpacity(255);
        }
        m_fields->broken.clear();
        m_fields->attackUntil = 0.0;
        PlayLayer::resetLevel();
    }
};

// true while the sword key is left at its default (swing when you jump)
static bool swingsOnJump() {
    for (auto const& bind : Mod::get()->getSettingValue<std::vector<Keybind>>("sword-key")) {
        if (bind.key == KEY_Space) return true;
    }
    return false;
}

$execute {
    listenForKeybindSettingPresses("sword-key", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat || swingsOnJump()) return;
        if (auto layer = PlayLayer::get()) {
            static_cast<SwordLayer*>(layer)->attack(true);
        }
    });
}

class $modify(GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (!down || button != 1 || !swingsOnJump()) return;
        if (auto layer = typeinfo_cast<PlayLayer*>(this)) {
            static_cast<SwordLayer*>(layer)->attack(isPlayer1);
        }
    }
};
