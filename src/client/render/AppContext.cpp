#include "AppContext.h"

namespace render {
    void AppContext::goTo (screens::ScreenId id) {
        requested = id;
    }
}
