#include <Arduino.h>

#include "PhotoFrameApp.h"

namespace {
odf::PhotoFrameApp app;
}

void setup()
{
    app.setup();
}

void loop()
{
    app.loop();
}
