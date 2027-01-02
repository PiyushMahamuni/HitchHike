#include "Telemetry.hpp"
#include <communication/Communicator.hpp>
#include <raylib.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <iostream>
#include <mutex>
#include <optional>

namespace
{
    using HitchHike::Simulation::Demo::Telemetry;
    using Clock = std::chrono::steady_clock;

    struct Sample
    {
        Telemetry state;
        Clock::time_point received;
    };

    Vector2 ToView(double x_m, double y_m)
    {
        constexpr float pixelsPerMetre = 180;
        return {static_cast<float>(x_m) * pixelsPerMetre, -static_cast<float>(y_m) * pixelsPerMetre};
    }
}

int main(int argc, char** argv)
{
    using namespace HitchHike::Communication;
    using namespace HitchHike::Simulation::Demo;
    using HitchHike::Diagnostics::OK;
    using namespace std::chrono_literals;

    std::mutex sampleMutex;
    std::optional<Sample> latest;
    Communicator comm;
    if (comm.InstallCommunicatorApp<RosCommunicatorApp>("viewer") != OK)
    {
        return 1;
    }
    RosCommunicatorApp* app = comm.GetCommunicatorApp<RosCommunicatorApp>("viewer");
    if (!app || app->Setup(argc, argv) != OK || app->Login("native2d_viewer") != OK ||
        app->CreateSubscriber<Telemetry>(TelemetryTopic, [&](const Telemetry& message)
        {
            const std::lock_guard<std::mutex> lock(sampleMutex);
            latest = Sample{message, Clock::now()};
            return OK;
        }) != OK)
    {
        std::cerr << "Could not subscribe to simulation telemetry\n";
        return 1;
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(1000, 700, "HitchHike | Native2D viewer");
    if (!IsWindowReady())
    {
        std::cerr << "Could not open the Raylib window\n";
        return 1;
    }
    SetTargetFPS(60);
    Camera2D camera{};
    camera.zoom = 1;
    std::deque<Vector2> trail;
    constexpr std::size_t maxTrailPoints = 1200;
    const Color background{16, 24, 36, 255};
    const Color grid{36, 51, 67, 255};
    const Color accent{63, 223, 188, 255};
    while (!WindowShouldClose() && comm.IsRunning())
    {
        std::optional<Sample> sample;
        {
            const std::lock_guard<std::mutex> lock(sampleMutex);
            sample = latest;
        }
        camera.offset = {GetScreenWidth() * 0.5f, GetScreenHeight() * 0.54f};
        camera.zoom = std::clamp(camera.zoom * std::pow(1.15f, GetMouseWheelMove()), 0.25f, 4.0f);
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
        {
            const Vector2 delta = GetMouseDelta();
            camera.target.x -= delta.x / camera.zoom;
            camera.target.y -= delta.y / camera.zoom;
        }
        if (IsKeyPressed(KEY_R))
        {
            camera.target = {};
            camera.zoom = 1;
        }
        if (sample)
        {
            const Vector2 position = ToView(sample->state.x_m, sample->state.y_m);
            if (trail.empty() || std::hypot(position.x - trail.back().x, position.y - trail.back().y) >= 1)
            {
                trail.push_back(position);
                if (trail.size() > maxTrailPoints)
                {
                    trail.pop_front();
                }
            }
        }

        BeginDrawing();
        ClearBackground(background);
        BeginMode2D(camera);
        for (int metre = -20; metre <= 20; ++metre)
        {
            DrawLineV(ToView(metre, -20), ToView(metre, 20), grid);
            DrawLineV(ToView(-20, metre), ToView(20, metre), grid);
        }
        for (std::size_t i = 1; i < trail.size(); ++i)
        {
            DrawLineEx(trail[i - 1], trail[i], 2, accent);
        }
        if (sample)
        {
            const Vector2 position = ToView(sample->state.x_m, sample->state.y_m);
            const float heading = static_cast<float>(sample->state.heading_rad);
            DrawRectanglePro({position.x, position.y, 84, 72}, {42, 36}, -heading * RAD2DEG, accent);
            DrawLineEx(position, {position.x + 55 * std::cos(heading), position.y - 55 * std::sin(heading)},
                       4, WHITE);
        }
        EndMode2D();
        DrawRectangle(0, 0, GetScreenWidth(), 89, background);
        DrawText("Native2D", 22, 15, 26, RAYWHITE);
        if (sample)
        {
            const Telemetry& state = sample->state;
            DrawText(TextFormat("x %.2f m   y %.2f m   heading %.2f rad   |   wheels L %.2f / R %.2f rad/s",
                                state.x_m, state.y_m, state.heading_rad,
                                state.wheel_velocity_radps[0], state.wheel_velocity_radps[1]),
                     22, 55, 17, RAYWHITE);
            if (Clock::now() - sample->received > 1s)
            {
                DrawText("Telemetry paused", 175, 21, 17, ORANGE);
            }
        }
        else
        {
            DrawText("Waiting for simulator telemetry", 22, 55, 17, GRAY);
        }
        DrawText("Drag to pan   |   Scroll to zoom   |   R to reset", 22, GetScreenHeight() - 29, 16, RAYWHITE);
        EndDrawing();
    }
    CloseWindow();
}
