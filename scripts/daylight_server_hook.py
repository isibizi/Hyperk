# Daylight fork: lets the firmware reach the Hyperk web server on port 80.
#
# That server is created inside the closed backend, which offers no way to get
# at it. The backend has to start it with AsyncWebServer::begin() though, and
# that function comes from the open ESPAsyncWebServer library, which is compiled
# from source in this build. This script adds one call to it:
#
#     if (hyperk_daylight_server_begin) hyperk_daylight_server_begin(this);
#
# The function is declared weak. src/daylight.cpp defines it on the boards that
# have the daylight feature; everywhere else the call is skipped.
#
# An earlier attempt used the linker option --wrap instead. On the ESP8266 that
# produced a hook whose entry address pointed at data, and the device restarted
# forever. scripts/check_entry_points.py guards against that kind of image.

import os

Import("env")

MARK = "// hyperk-daylight-hook"
DECLARATION = (
    MARK + "\n"
    'extern "C" void hyperk_daylight_server_begin(void *server) __attribute__((weak));\n\n'
)
ANCHOR = "void AsyncWebServer::begin() {\n"
CALL = (
    "  if (hyperk_daylight_server_begin) {\n"
    "    hyperk_daylight_server_begin(this);\n"
    "  }\n"
)

source = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "ESPAsyncWebServer", "src", "WebServer.cpp")

if not os.path.exists(source):
    # the sync web server builds (ESP32-S2) do not install this library
    print("[DaylightHook] %s not present, nothing to do" % source)
else:
    text = open(source, encoding="utf-8").read()
    if MARK in text:
        print("[DaylightHook] already in place")
    elif text.count(ANCHOR) != 1:
        print("[DaylightHook] ERROR: AsyncWebServer::begin() not found in %s, the library changed" % source)
        Exit(1)
    else:
        text = text.replace(ANCHOR, DECLARATION + ANCHOR + CALL)
        open(source, "w", encoding="utf-8").write(text)
        print("[DaylightHook] added to AsyncWebServer::begin()")
