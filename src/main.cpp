#include <windows.h>

#include "app.h"

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int) {
    App app;
    return app.run(instance);
}
