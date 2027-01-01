#include "neopixel_webapp.hpp"
#include "neopixel.hpp"
#include "animation_action.hpp"

extern NeopixelGrid grid;  

bool NeopixelWebapp::matches(const char* verb, const char* path){
    bool accept = false;
    if(strcmp(verb,"GET") == 0) {
        accept = 
            strncmp(path,"/set",4) == 0 ||
            strncmp(path,"/cycle",6) == 0 ||
            strncmp(path,"/colour",7) == 0 ||
            strncmp(path,"/ripples",8) == 0 ||
            strncmp(path,"/spokes",7) == 0 ||
            strncmp(path,"/horizontal",11) == 0 ||
            strncmp(path,"/vertical",9) == 0 ||
            strncmp(path,"/sparkle",8) == 0 ||
            strncmp(path,"/show",5) == 0 ||
            strcmp(path,"/animate") == 0 ||
            strcmp(path,"/shake") == 0 ||
            false;
            ;
        if(accept) printf("Neopixel Webapp Accepting path %s\n", path);
    }
    return accept;
}

// Settings are sent before the start command, so that the animation starts with them.
// Returns false if there's no animation of the given name.
static bool animate(HttpRequest& request){
    typedef AnimationAction::Setting Setting;
    static const struct { const char* name; Setting setting; } settings[] = {
        {"direction", Setting::DIRECTION},
        {"strength", Setting::STRENGTH},
        {"turn", Setting::TURN},
        {"shake", Setting::SHAKE_INTERVAL},
        {"brightness", Setting::BRIGHTNESS},
    };

    const char* name = 0;
    BlockListIter<Parameter> iter = request.Parameters().iter();
    Parameter* p;
    while((p = iter.next()) != 0){
        if(!p->value()) continue;
        if(strcmp(p->name(), "name") == 0) name = p->value();
        for(const auto& s : settings){
            if(strcmp(p->name(), s.name) == 0) grid.animationSettingAsync((int)s.setting, p->asFloat());
        }
    }

    if(name){
        int animation = AnimationAction::find(name);
        if(animation < 0) return false;
        grid.animateAsync(animation);
    }
    return true;
}

void NeopixelWebapp::process( HttpRequest& request, HttpResponse& response){

    printf("Neopixel Webapp Processing request for %s\n",request.path());
    unsigned int rate = 1;
    uint32_t rgb = 0;
    int w = 0;
    float increment = 0.1f;
    float value = 0.0f;
    float hue = 0.0f;
    float hue2 = -1.0f;
    float count = 1.0f;

    // /animate starts an animation if there's a name, and changes any settings given.
    if(strcmp(request.path(),"/animate") == 0){
        bool ok = animate(request);
        response.setStatus(ok ? 200 : 400, ok ? "OK" : "Bad Request");
        response.addHeader("Server", "PicoW");
        response.addHeader("Access-Control-Allow-Origin","*");
        return;
    }

    BlockListIter<Parameter> iter = request.Parameters().iter();
    Parameter* p;
    while(p = iter.next()){
        printf("Parameter %s -> %s\n", p->name(), p->value());
        if(strcmp(p->name(), "rate") == 0) rate = (unsigned) p->asInt();
        if(strcmp(p->name(), "white") == 0) w = p->asInt();
        if(strcmp(p->name(), "rgb") == 0) rgb = p->asRgb();
        if(strcmp(p->name(), "inc") == 0) increment = p->asFloat();
        if(strcmp(p->name(), "value") == 0) value = p->asFloat();
        if(strcmp(p->name(), "hue") == 0) hue = p->asFloat();
        if(strcmp(p->name(), "hue2") == 0) hue2 = p->asFloat();
        if(strcmp(p->name(), "count") == 0) count = p->asFloat();

    }

    if(strncmp(request.path(),"/set",4) == 0) {
         grid.setAsync(rgb, w);
    } else if(strncmp(request.path(),"/cycle",6) == 0) {
        grid.rateAsync(rate);
    } else if (strncmp(request.path(),"/colour",7) == 0){
        grid.colourChangeAsync(value, increment, w);
    } else if (strncmp(request.path(),"/ripples",8) == 0) {
        grid.rippleAsync(hue, hue2, value, (int) increment, count, w);
    } else if (strncmp(request.path(),"/spokes",7) == 0) {
        grid.spokesAsync(hue, hue2, value, increment, count, w);
    } else if (strncmp(request.path(),"/horizontal",11) == 0) {
        grid.horizontalAsync(hue, hue2, value, increment, count, w);
    } else if (strncmp(request.path(),"/vertical",9) == 0) {
        grid.verticalAsync(hue, hue2, value, increment, count, w);
    } else if (strncmp(request.path(),"/sparkle",8) == 0) {
        grid.sparkleAsync();
    } else if (strcmp(request.path(),"/shake") == 0) {
        grid.animationShakeAsync();
    } else if (strncmp(request.path(),"/show",5) == 0)  {
        printf("Radius\n");
        int idx = 0;
        for(int iy=0; iy<GRID_HEIGHT; ++iy){
            for(int ix=0; ix<GRID_WIDTH;++ix){
                float r = grid.coordinate(idx).r;
                printf("%f\t", r);
                ++idx;
            }
            printf("\n");
        }
        printf("Theta\n");
        idx = 0;
        for(int iy=0; iy<GRID_HEIGHT; ++iy){
            for(int ix=0; ix<GRID_WIDTH;++ix){
                float t = grid.coordinate(idx).theta;
                printf("%f\t", t);
                ++idx;
            }
            printf("\n");
        }
 
    } else {

    }
  

    response.setStatus(200,"OK");
    response.addHeader("Server", "PicoW");
    response.addHeader("Access-Control-Allow-Origin","*");
    
}
