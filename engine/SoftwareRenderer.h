// SoftwareRenderer.h : Include file for standard system include files,
// or project specific include files.

#pragma once

#include <iostream>
#include <chrono> // For tracking time
#include <algorithm>
#include <glm/glm.hpp>

#include <window.h>
#include <rasterizer.h>

// PROFILING 
#include <profiling.h>

class Renderer {
public: 
	Renderer() {
		rasterizer.init(windowManager.getWidth(), windowManager.getHeight());
		rasterizer.addDraw(rendering_structs::GeometryBuffer::buildPrimitive(
			rendering_structs::GeometryBuffer::PrimitiveType::Cube
		));
	};

	void render(profiling::Profiler& profiler) {
		uint32_t frameCount = 0; 


		while (running) {
			// Modifies internal rasterizer image, will compile to SDL_Texture to be displayed
			profiler.begin("Rasterizer::draw()");
			rasterizer.draw(frameCount, profiler);
			profiler.end();

			profiler.begin("WindowManager::RenderLoop()");
			running = windowManager.renderLoop(rasterizer.framebufferData());			
			profiler.end();

			frameCount++;

			profiler.log();
		}
	}

	void cleanup() {
		if (running == false) {
			windowManager.cleanupSDL();
		}
	}

private: 
	bool running = true;

	WindowManager windowManager;
	Rasterizer rasterizer;
};


class App {
public: 
	App() = default;

	void run() {
		renderer.render(profiler);
	}

private:
	Renderer renderer;
	profiling::Profiler profiler;
};
