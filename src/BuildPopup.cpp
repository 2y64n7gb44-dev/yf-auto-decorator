#include "BuildPopup.hpp"
#include "DecoratorPopup.hpp"
#include "EditorIntegration.hpp"
#include "MusicSelector.hpp"
#include "Online.hpp"
#include <random>

using namespace geode::prelude;

namespace yfad {
    static constexpr float kWidth = 420.f, kHeight = 260.f;
    static constexpr std::array kLengths {30, 60, 90, 120, 180};

    // -------------------------------------------------------------------- saved options
    BuildOptions& buildOptions() {
        static BuildOptions options = [] {
            BuildOptions o;
            auto mod = Mod::get();
            o.seconds = static_cast<int>(mod->getSavedValue<int64_t>("build-seconds", 60));
            if (!ranges::contains(kLengths, o.seconds)) o.seconds = 60;
            auto modes = mod->getSavedValue<int64_t>("build-modes", (1 << kModeCount) - 1);
            for (int i = 1; i < kModeCount; ++i) o.modes[i] = modes >> i & 1;
            o.speedChanges = mod->getSavedValue<bool>("build-speeds", true);
            o.decorate = mod->getSavedValue<bool>("build-decorate", true);
            o.music = mod->getSavedValue<bool>("build-music", true);
            return o;
        }();
        return options;
    }

    static void storeOptions() {
        auto const& o = buildOptions();
        auto mod = Mod::get();
        int64_t modes = 1;
        for (int i = 1; i < kModeCount; ++i) if (o.modes[i]) modes |= int64_t {1} << i;
        mod->setSavedValue<int64_t>("build-seconds", o.seconds);
        mod->setSavedValue<int64_t>("build-modes", modes);
        mod->setSavedValue("build-speeds", o.speedChanges);
        mod->setSavedValue("build-decorate", o.decorate);
        mod->setSavedValue("build-music", o.music);
    }

    static CCLabelBMFont* text(CCNode* parent, char const* value, CCPoint pos, float scale, char const* font, CCPoint anchor) {
        auto label = CCLabelBMFont::create(value, font);
        label->setScale(scale);
        label->setAnchorPoint(anchor);
        label->setPosition(pos);
        parent->addChild(label);
        return label;
    }

    // -------------------------------------------------------------------- menu
    BuildPopup* BuildPopup::open(LevelEditorLayer* layer, Done done) {
        auto popup = new BuildPopup;
        if (!popup->init(layer, std::move(done))) {
            delete popup;
            return nullptr;
        }
        popup->autorelease();
        popup->show();
        return popup;
    }

    bool BuildPopup::init(LevelEditorLayer* layer, Done done) {
        if (!Popup::init(kWidth, kHeight)) return false;
        m_editor = layer;
        m_done = std::move(done);
        this->setID("build-popup"_spr);
        this->setTitle("Build Level", "goldFont.fnt", 0.7f, 16.f);

        auto panel = [&](CCRect area) {
            auto bg = NineSlice::create("square02b_001.png");
            bg->setScale(0.5f);
            bg->setContentSize(area.size * 2.f);
            bg->setColor({0, 0, 0});
            bg->setOpacity(75);
            bg->setPosition({area.getMidX(), area.getMidY()});
            m_mainLayer->addChild(bg, -1);
        };
        panel({14, 100, 392, 130});
        panel({14, 34, 392, 60});

        // The faces of the game, in the order of the difficulties
        constexpr std::array frames {1, 2, 3, 4, 5, 7, 8, 6, 9, 10};
        for (int i = 0; i < kDifficultyCount; ++i) {
            auto card = CCSprite::create();
            card->setContentSize({74, 60});
            auto face = CCSprite::createWithSpriteFrameName(fmt::format("difficulty_{:02}_btn_001.png", frames[i]).c_str());
            if (face) {
                auto size = face->getContentSize();
                face->setScale(std::min(42.f / size.height, 58.f / size.width));
                face->setPosition({37, 37});
                card->addChild(face);
            }
            // The normal faces already have their name below them; all demons just say "demon".
            if (i >= static_cast<int>(Difficulty::EasyDemon)) {
                text(card, kDifficultyNames[i], {37, 8}, 0.32f, "bigFont.fnt", {0.5f, 0.5f})->limitLabelWidth(70, 0.32f, 0.1f);
            }
            auto button = CCMenuItemSpriteExtra::create(card, this, menu_selector(BuildPopup::onDifficulty));
            button->setTag(i);
            button->setID(fmt::format("difficulty-{}", i));
            button->setPosition({54.f + (i % 5) * 78, 197.f - (i / 5) * 63});
            button->m_scaleMultiplier = 1.1f;
            m_buttonMenu->addChild(button);
        }

        // Options
        auto toggle = [&](char const* name, CCPoint pos, bool& value, char const* id) {
            auto toggler = Toggler::createWithStandardSprites(0.5f, [&value](Toggler*, bool on) { value = on; });
            toggler->setAnchorPoint({0.5f, 0.5f});
            toggler->setPosition(pos);
            toggler->setToggled(value);
            toggler->setID(id);
            m_mainLayer->addChild(toggler);
            text(m_mainLayer, name, {pos.x + 11, pos.y}, 0.3f, "bigFont.fnt", {0, 0.5f});
        };
        auto& o = buildOptions();
        toggle("Ship", {30, 78}, o.modes[static_cast<int>(Mode::Ship)], "ship");
        toggle("Ball", {88, 78}, o.modes[static_cast<int>(Mode::Ball)], "ball");
        toggle("UFO", {146, 78}, o.modes[static_cast<int>(Mode::Ufo)], "ufo");
        toggle("Wave", {202, 78}, o.modes[static_cast<int>(Mode::Wave)], "wave");
        toggle("Speed changes", {30, 50}, o.speedChanges, "speeds");
        toggle("Decorate", {140, 50}, o.decorate, "decorate");
        toggle("Music", {216, 50}, o.music, "music");

        text(m_mainLayer, "Length", {330, 82}, 0.35f, "bigFont.fnt", {0.5f, 0.5f});
        m_length = text(m_mainLayer, "", {330, 60}, 0.5f, "goldFont.fnt", {0.5f, 0.5f});
        for (int dir : {-1, 1}) {
            auto arrow = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
            arrow->setScale(0.55f);
            arrow->setFlipX(dir > 0);
            auto button = CCMenuItemSpriteExtra::create(arrow, this, menu_selector(BuildPopup::onLength));
            button->setTag(dir);
            button->setID(dir < 0 ? "shorter" : "longer");
            button->setPosition({330.f + dir * 45, 60});
            m_buttonMenu->addChild(button);
        }
        this->updateLength();

        m_status = text(m_mainLayer, "", {20, 19}, 0.6f, "chatFont.fnt", {0, 0.5f});
        auto remove = ButtonSprite::create("Remove Level", "bigFont.fnt", "GJ_button_06.png", 0.6f);
        remove->setScale(0.5f);
        auto button = CCMenuItemSpriteExtra::create(remove, this, menu_selector(BuildPopup::onRemove));
        button->setPosition({368, 19});
        button->setID("remove-built");
        m_buttonMenu->addChild(button);
        this->setStatus("Click a difficulty to build a level.");
        return true;
    }

    void BuildPopup::setStatus(std::string const& value, ccColor3B color) {
        m_status->setString(value.c_str());
        m_status->setColor(color);
        m_status->limitLabelWidth(300, 0.6f, 0.1f);
    }

    void BuildPopup::updateLength() {
        int s = buildOptions().seconds;
        m_length->setString(fmt::format("{}:{:02}", s / 60, s % 60).c_str());
    }

    void BuildPopup::onLength(CCObject* sender) {
        int at = 0, count = static_cast<int>(kLengths.size());
        while (at + 1 < count && kLengths[at] != buildOptions().seconds) ++at;
        buildOptions().seconds = kLengths[(at + sender->getTag() + count) % count];
        this->updateLength();
    }

    void BuildPopup::onDifficulty(CCObject* sender) { this->build(static_cast<Difficulty>(sender->getTag())); }

    void BuildPopup::build(Difficulty difficulty) {
        if (m_busy) return;
        auto count = editor::findBuilt(m_editor).size();
        if (!count) return this->start(difficulty);
        createQuickPopup("Build Level", "The level that was <cy>built before</c> and its decoration are replaced.\nA backup is made first.", "Cancel", "Build",
            [self = Ref<BuildPopup>(this), difficulty](auto, bool yes) { if (yes) self->start(difficulty); });
    }

    void BuildPopup::start(Difficulty difficulty) {
        if (m_busy) return;
        m_busy = true;
        m_difficulty = difficulty;
        this->setStatus(fmt::format("Building and testing a level ({})...", kDifficultyNames[static_cast<size_t>(difficulty)]));
        // The text has to be drawn first.
        this->scheduleOnce(schedule_selector(BuildPopup::run), 0.05f);
    }

    void BuildPopup::run(float) {
        auto const& o = buildOptions();
        BuildConfig config;
        config.seed = std::random_device {}();
        config.seconds = o.seconds;
        config.difficulty = m_difficulty;
        config.modes = o.modes;
        config.speedChanges = o.speedChanges;
        // The song comes first, because the level is built on its beat. A song the user picked stays.
        auto level = m_editor->m_level;
        int oldTrack = level->m_audioTrack, oldSong = level->m_songID;
        std::string song;
        bool musicAllowed = o.music && online::allowed(online::Feature::AutoMusic);
        if (musicAllowed) {
            if (!music::hasCustomSong(level)) song = music::apply(level, currentConfig().style, static_cast<float>(m_difficulty));
            if (online::allowed(online::Feature::BeatSync)) config.beat = music::beatOf(m_editor);
        }
        auto result = editor::buildLevel(m_editor, config);
        m_busy = false;
        if (result.isErr()) {
            level->m_audioTrack = oldTrack;
            level->m_songID = oldSong;
            return this->setStatus(result.unwrapErr(), {255, 190, 90});
        }
        if (config.beat.found()) song = fmt::format("{} ({:.0f} BPM, clicks on the beat)", song.empty() ? "your song" : song, config.beat.bpm());
        else if (musicAllowed && online::allowed(online::Feature::BeatSync)) song = song.empty() ? "your song, but its beat was not found (is it downloaded?)" : song;
        Notification::create(fmt::format("{} level built", kDifficultyNames[static_cast<size_t>(m_difficulty)]), NotificationIcon::Success)->show();
        Ref<BuildPopup> keep(this);
        auto done = std::move(m_done);
        this->onClose(nullptr);
        if (done) done(o.decorate, song);
    }

    void BuildPopup::onRemove(CCObject*) {
        if (m_busy) return;
        auto count = editor::findBuilt(m_editor).size();
        if (!count) return this->setStatus("There is no built level here.", {255, 190, 90});
        createQuickPopup("Remove Level", fmt::format("Remove the <cy>{}</c> blocks, spikes and portals that were built, and their decoration?\nYour own objects stay.", count), "Cancel", "Remove",
            [self = Ref<BuildPopup>(this)](auto, bool yes) {
                if (!yes) return;
                auto removed = editor::removeBuilt(self->m_editor);
                if (removed.isErr()) return self->setStatus(removed.unwrapErr(), {255, 110, 110});
                self->setStatus(fmt::format("Removed {} objects.", removed.unwrap()), {130, 255, 130});
            });
    }

    void BuildPopup::onClose(CCObject* sender) {
        if (m_busy) return;
        storeOptions();
        Popup::onClose(sender);
    }
}
