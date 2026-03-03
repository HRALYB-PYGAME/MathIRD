#include "raylib.h"
#include <GL/gl.h>

int main(int argc, char** argv){
    // var to btn
    //return 0;

    InitWindow(1600, 900, "MathIRD");
    SetConfigFlags(FLAG_WINDOW_UNDECORATED);

    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(BLACK);

        DrawFPS(10, 10);
        DrawText(TextFormat("GPU: %s", glGetString(GL_RENDERER)), 10, 40, 20, GREEN);

        EndDrawing();
    }

    CloseWindow();
    return 0;
}