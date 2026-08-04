#include <SnowEngine.h>
#include <iostream>

int main(int argc, char *argv[]) {
    SnowEngine::Application app = SnowEngine::Application(true);

    app.Run();

    return 0;
}