#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>

using namespace geode::prelude;

static async::TaskHolder<web::WebResponse> g_holder;

static asp::fs::Path texDir() {
    return Mod::get()->getSaveDir() / "uhd";
}

// Подключаем папку с текстурами при каждом запуске игры
$on_mod(Loaded) {
    if (Mod::get()->getSavedValue<bool>("installed", false)) {
        CCFileUtils::get()->addPriorityPath((texDir() / "Resources").string().c_str());
        CCFileUtils::get()->addPriorityPath(texDir().string().c_str());
    }
}

static Result<> installPack(web::WebResponse& resp) {
    if (!resp.ok()) {
        return Err("Ошибка сервера: {}", resp.code());
    }
    auto zip = Mod::get()->getSaveDir() / "uhd.zip";
    GEODE_UNWRAP(resp.into(zip));
    GEODE_UNWRAP_INTO(auto unzip, file::Unzip::create(zip));
    GEODE_UNWRAP(unzip.extractAllTo(texDir()));
    return Ok();
}

static void startDownload() {
    auto url = Mod::get()->getSettingValue<std::string>("pack-url");

    g_holder.spawn(
        web::WebRequest().get(url),
        [](web::WebResponse resp) {
            auto res = installPack(resp);
            if (!res) {
                FLAlertLayer::create(
                    "Ошибка",
                    fmt::format("Не удалось установить текстуры: {}", res.unwrapErr()),
                    "OK"
                )->show();
                return;
            }
            Mod::get()->setSavedValue("installed", true);
            createQuickPopup(
                "Готово",
                "Текстуры установлены! Перезапусти игру, затем выбери качество High в настройках.",
                "Позже", "Перезапустить",
                [](FLAlertLayer*, bool restart) {
                    if (restart) utils::game::restart(true);
                }
            );
        }
    );
}

class $modify(HTMenuLayer, MenuLayer) {
    void showPrompt(float) {
        if (!this->getParent()) return;
        createQuickPopup(
            "High Textures",
            "Установить High текстуры? Потребуется скачать файлы.",
            "Позже", "Установить",
            [](FLAlertLayer*, bool install) {
                if (install) startDownload();
            }
        );
    }

    bool init() {
        if (!MenuLayer::init()) return false;

        static bool s_asked = false;
        if (!s_asked && !Mod::get()->getSavedValue<bool>("installed", false)) {
            s_asked = true;
            this->scheduleOnce(schedule_selector(HTMenuLayer::showPrompt), 1.0f);
        }
        return true;
    }
};
