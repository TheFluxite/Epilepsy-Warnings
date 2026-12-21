#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/utils/web.hpp>

using namespace geode::prelude;

class $modify(MyLevelInfoLayer, LevelInfoLayer) {
    struct Fields {
        async::TaskHolder<web::WebResponse> m_request;
    };

public:
    bool init(GJGameLevel* level, bool p1) {
        if (!LevelInfoLayer::init(level, p1)) 
            return false;

        int levelID = level->m_levelID.value(); // convert m_levelID to human-readable/human-expected level ID value for the API, otherwise the API will return incorrect results

        // Only check if level ID is valid
        if (levelID < 1) {
            log::warn("Invalid level ID!");
            return true;
        }

        // Construct API URL
        auto url = fmt::format(
            "https://epilepsywarningapi.fluxitegmd.workers.dev/id/{}", 
            levelID
        );
        // log::info("Checking epilepsy warning for level {}", levelID);

        // Send the request; it's cancelled automatically if the layer is destroyed first
        m_fields->m_request.spawn(
            web::WebRequest().get(url),
            [this, levelID](web::WebResponse response) {
                if (!response.ok()) {
                    log::warn("API request for {} failed (code {})", levelID, response.code());
                    return;
                }
                handleApiResponse(response);
            }
        );

        return true;
    }

private:
    void handleApiResponse(web::WebResponse const& response) {
        auto result = response.string().unwrapOr("false");
        
        if (result != "true") {
            return;
        }
        
        auto warningAlert = FLAlertLayer::create(
            "WARNING!", 
            "This level is in the Epileptic Warnings Database and may contain seizure-inducing effects!",
            "OK"
        );

        if (warningAlert) {
            FMODAudioEngine::sharedEngine()->playEffect("chestClick.ogg");
            // Attach to this layer: by default the alert goes on the running scene, which is the
            // temporary transition scene (deleted when the fade ends) if the API answers quickly
            warningAlert->m_scene = this;
            warningAlert->show();
        }
    }
};