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
		//rasterizer.init(windowManager.getWidth(), windowManager.getHeight());
		//rasterizer.addDraw(rendering_structs::GeometryBuffer::buildPrimitive(
		//	rendering_structs::GeometryBuffer::PrimitiveType::Triangle
		//));
	};

	void render(profiling::Profiler& profiler, profiling::chromium_trace::Profiler& trace_profiler) {
		uint32_t frameCount = 0; 


		while (running) {
			// Modifies internal rasterizer image, will compile to SDL_Texture to be displayed

			//{
			//	PROFILE_SCOPE_TEXT(profiler, "Rasterizer::draw");
			//	PROFILE_SCOPE(trace_profiler, "Rasterizer::draw");

			//	rasterizer.draw(frameCount, profiler, trace_profiler);
			//}

			//{
			//	PROFILE_SCOPE_TEXT(profiler, "WindowManager::renderLoop");
			//	PROFILE_SCOPE(trace_profiler, "WindowManager::renderLoop");

			//	running = windowManager.renderLoop_software(rasterizer.framebufferData());
			//}

			// ACCELERATED PATH : 
			running = windowManager.renderLoop_accelerated();

			frameCount++;

			//#if USE_TEXT_PROFILER
			//	profiler.log();
			//#endif
		}
	}

	void cleanup() {
		if (running == false) {
			windowManager.cleanupSDL();
		}
	}

private: 
	bool running = true;

	WindowManager windowManager = WindowManager(WindowManager::RenderingMode::ACCELERATED);
	Rasterizer rasterizer;
};


class App {
public: 
	App() = default;

	void run() {
		renderer.render(profiler, trace_profiler);
	}

private:
	Renderer renderer;
	profiling::Profiler profiler;
	profiling::chromium_trace::Profiler trace_profiler;
};
