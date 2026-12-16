#pragma once

#include "Core/Application.h"

extern SnowEngine::Application *SnowEngine::CreateApplication();

int main(int argc, char **argv) {
    SnowEngine::Application *app = SnowEngine::CreateApplication();

    app->Run();
    delete app;
    return 0;
}