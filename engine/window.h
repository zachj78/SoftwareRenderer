#pragma once

// Windowing managment class, using SDL3
#define NOMINMAX
#include <SDL3/SDL.h>
#include <stdio.h>
#include <vector>

class WindowManager {
public: 
	WindowManager() {
		initSDL();
		std::cout << "Constructed WindowManager\n";
	}


	void initSDL() {
		initWindowPtr();
		initSDLRenderer();
	}

	bool renderLoop(const std::vector<uint32_t>& pixels) {
		SDL_Event event;

		while (SDL_PollEvent(&event)) {
			if (event.type == SDL_EVENT_QUIT) {
				return false;
			}
		}

		SDL_SetRenderTarget(sdlRendererPtr, renderedTexture);

		SDL_UpdateTexture(renderedTexture, 
			nullptr, 
			pixels.data(),
			width * sizeof(uint32_t)
		);

		SDL_RenderClear(sdlRendererPtr);

		SDL_RenderTexture(
			sdlRendererPtr,
			renderedTexture,
			nullptr,
			nullptr
		);

		SDL_RenderPresent(sdlRendererPtr);

		return true;
	}

	void cleanupSDL() {
		SDL_DestroyWindow(windowPtr);
		SDL_DestroyRenderer(sdlRendererPtr);
		SDL_Quit();
	}

	// Getters
	uint32_t getWidth() {
		return width;
	}
	uint32_t getHeight() {
		return height;
	}

private:
	void initWindowPtr() {
		if (SDL_Init(SDL_INIT_VIDEO) < 0) {
			printf("Couldn't initialize SDL: %s\n", SDL_GetError());
			std::abort();
		}

		windowPtr = SDL_CreateWindow("Main_Window",
			width, height,
			SDL_WINDOW_RESIZABLE
		);
	}

	void initSDLRenderer() {
		sdlRendererPtr = SDL_CreateRenderer(
			windowPtr, NULL
		);

		renderedTexture = SDL_CreateTexture(
			sdlRendererPtr, 
			SDL_PIXELFORMAT_RGBA32,
			SDL_TEXTUREACCESS_STREAMING, 
			width, height
		);
	}

private:
	SDL_Window* windowPtr = nullptr;
	SDL_Renderer* sdlRendererPtr = nullptr;
	SDL_Texture* renderedTexture = nullptr;

	uint32_t width = 1200;
	uint32_t height = 800;

};