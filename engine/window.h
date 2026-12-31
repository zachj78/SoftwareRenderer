#pragma once

// Windowing managment class, using SDL3
#define NOMINMAX
#include <glad/gl.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <vector>
#include <SDL3/SDL_opengl.h>

class WindowManager {
public: 
	enum RenderingMode : uint32_t {
		ACCELERATED, SOFTWARE
	};

	WindowManager(RenderingMode p_mode) {
		std::cout << "INITIALIZING WINDOW MANAGER\n";

		switch (p_mode) {
		case(RenderingMode::ACCELERATED): {
			std::cout << "RENDERING ACCELERATED\n";
			initSDL_accelerated();
			break;
		};
		case(RenderingMode::SOFTWARE): {
			std::cout << "RENDERING SOFTWARE\n";
			initSDL_software();
			break;
		};
		default: break; 
		}
		std::cout << "Constructed WindowManager\n";
	}

	// Creates a software rendered SDL context
	void initSDL_software() {
		initWindowPtr();
		initSDLRenderer();
	}

	// Creates an OpenGL hardware accelerated renderer -> SDL context
	void initSDL_accelerated() {
		std::cout << "[initSDL_accelerated] entered\n";
		if (!SDL_Init(SDL_INIT_VIDEO)) {
			std::cerr << SDL_GetError() << "\n";
			std::abort();
		}

		// request opengl 3.3
		SDL_GL_SetAttribute(
			SDL_GL_CONTEXT_MAJOR_VERSION, 3
		);
		SDL_GL_SetAttribute(
			SDL_GL_CONTEXT_MINOR_VERSION, 3
		);
		SDL_GL_SetAttribute(
			SDL_GL_CONTEXT_PROFILE_MASK,
			SDL_GL_CONTEXT_PROFILE_CORE
		);

		windowPtr = SDL_CreateWindow(
			"main",
			width, height,
			SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE
		);

		if (!windowPtr) {
			std::cerr << SDL_GetError() << "\n";
			std::abort();
		}

		// Create OpenGL context
		glContext = SDL_GL_CreateContext(windowPtr);

		if (!glContext) {
			std::cerr << SDL_GetError() << "\n";
			std::abort();
		}

		SDL_GL_MakeCurrent(windowPtr, glContext);

		// Initialize GLAD2
		if (!gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress)) {
			std::cerr << "Failed to initialize GLAD2\n";
			std::abort();
		}

		std::cout << "OpenGL version: " << glGetString(GL_VERSION) << "\n";

		std::cout << "[initSDL_accelerated] exiting\n";

		initOpenGL();
	}

	bool renderLoop_software(const std::vector<uint32_t>& pixels) {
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

	bool renderLoop_accelerated() {
		SDL_Event event;

		// 1. Handle events
		while (SDL_PollEvent(&event)) {
			if (event.type == SDL_EVENT_QUIT) {
				std::cout << "[SDL] : QUITTING APPLICATION\n";
				return false;
			}

			// Handle window resizing
			if (event.type == SDL_EVENT_WINDOW_RESIZED) {
				width = event.window.data1;
				height = event.window.data2;

				glViewport(0, 0, width, height);
			}
		}

		// 2. Clear the screen
		glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		// 3. Render scene
		// Use shader
		glUseProgram(shaderProgram);

		// Draw quad
		glBindVertexArray(vao);
		glDrawArrays(GL_TRIANGLES, 0, 6);

		glBindVertexArray(0);

		// 4. Present the rendered frame
		SDL_GL_SwapWindow(windowPtr);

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

	void initOpenGL() {
		std::cout << "[initOpenGL] entering\n";
		// Create texture
		glGenTextures(1, &gl_renderedTexture);
		glBindTexture(GL_TEXTURE_2D, gl_renderedTexture);

		glTexImage2D(
			GL_TEXTURE_2D,
			0,
			GL_RGBA8,
			width,
			height,
			0,
			GL_RGBA,
			GL_UNSIGNED_BYTE,
			nullptr
		);

		glTexParameteri(
			GL_TEXTURE_2D,
			GL_TEXTURE_MIN_FILTER,
			GL_NEAREST
		);

		glTexParameteri(
			GL_TEXTURE_2D,
			GL_TEXTURE_MAG_FILTER,
			GL_NEAREST
		);

		// Fullscreen quad vertices
		float vertices[] = {
			// Position       // Texture coordinates
			-1.0f, -1.0f,     0.0f, 1.0f,
			 1.0f, -1.0f,     1.0f, 1.0f,
			 1.0f,  1.0f,     1.0f, 0.0f,

			-1.0f, -1.0f,     0.0f, 1.0f,
			 1.0f,  1.0f,     1.0f, 0.0f,
			-1.0f,  1.0f,     0.0f, 0.0f
		};

		glGenVertexArrays(1, &vao);
		glGenBuffers(1, &vbo);

		glBindVertexArray(vao);

		glBindBuffer(GL_ARRAY_BUFFER, vbo);

		glBufferData(
			GL_ARRAY_BUFFER,
			sizeof(vertices),
			vertices,
			GL_STATIC_DRAW
		);

		glVertexAttribPointer(
			0, 2, GL_FLOAT, GL_FALSE,
			4 * sizeof(float), (void*)0
		);

		glEnableVertexAttribArray(0);

		glVertexAttribPointer(
			1, 2, GL_FLOAT, GL_FALSE,
			4 * sizeof(float),
			(void*)(2 * sizeof(float))
		);

		glEnableVertexAttribArray(1);

		// Compile and link shaders
		createShaders();

		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		
		std::cout << "[initOpenGL] exiting\n";
	}

	void createShaders() {
		std::cout << "[createShaders] entering\n";
		const char* vertexSource = R"(
            #version 330 core

            layout(location = 0) in vec2 position;
            layout(location = 1) in vec2 texCoord;

            out vec2 uv;

            void main() {
                uv = texCoord;
                gl_Position = vec4(position, 0.0, 1.0);
            }
        )";

		const char* fragmentSource = R"(
            #version 330 core

            in vec2 uv;

            out vec4 FragColor;

            uniform sampler2D screenTexture;

            void main() {
                FragColor = vec4(1.0, 0.0, 0.0, 1.0);
            }
        )";

		GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
		glShaderSource(vertexShader, 1, &vertexSource, nullptr);
		glCompileShader(vertexShader);

		GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
		glShaderSource(fragmentShader, 1, &fragmentSource, nullptr);
		glCompileShader(fragmentShader);

		shaderProgram = glCreateProgram();

		glAttachShader(shaderProgram, vertexShader);
		glAttachShader(shaderProgram, fragmentShader);

		glLinkProgram(shaderProgram);

		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		glUseProgram(shaderProgram);

		glUniform1i(
			glGetUniformLocation(shaderProgram, "screenTexture"),
			0
		);
		std::cout << "[createShaders] exit\n";
	}

private:

	RenderingMode renderingMode = RenderingMode::ACCELERATED;

	SDL_Window* windowPtr = nullptr;
	SDL_GLContext glContext = nullptr;

	SDL_Renderer* sdlRendererPtr = nullptr;
	SDL_Texture* renderedTexture = nullptr;

	GLuint gl_renderedTexture = 0;
	GLuint shaderProgram = 0;

	GLuint vao = 0;
	GLuint vbo = 0;

	uint32_t width = 1200;
	uint32_t height = 800;
};