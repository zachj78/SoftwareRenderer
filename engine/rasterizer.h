#pragma once

#include <iostream>
#include <vector>
#include <algorithm>
#include <array>

#include <glm/glm.hpp>
#include <glm/common.hpp> // for glm::min/max
#include <glm/gtc/matrix_transform.hpp>

#include <profiling.h>

namespace rendering_structs {
	// Camera matrix
	struct MVP {
	private: 
	public: 
		glm::mat4 model = glm::mat4(1.0);
		glm::mat4 view = glm::mat4(1.0);
		glm::mat4 proj = glm::mat4(1.0);

	public: 
		struct ScreenCoords {
			glm::vec2 xy;
			float ndcZ;
		};

		// Rotate camera 
		void rotateCam_Orbit(float deg) {
			glm::mat4 invView = glm::inverse(view);
			glm::vec3 camPos = glm::vec3(invView[3]);
			
			float angle = glm::radians(deg);

			// Generate rotation matrix
			glm::mat4 rotation = glm::rotate(
				glm::mat4(1.0f), 
				angle, 
				glm::vec3(0.0f, 1.0f, 0.0f)
			);

			glm::vec3 rotatedPos = glm::vec3(rotation * glm::vec4(camPos, 1.0f));
			
			view = glm::lookAt(
				rotatedPos, 
				glm::vec3(0.0f), 
				glm::vec3(0.0f, 1.0f, 0.0f)
			);
		}

		glm::vec4 toClip(glm::vec3 in_pos) {
			glm::vec4 clip = proj * view * model * glm::vec4(in_pos, 1.0f);

			return clip;
		}

		static ScreenCoords toScreenCoords(
			glm::vec4 inNDC,
			uint32_t p_screenWidth, 
			uint32_t p_screenHeight
		) {
			float screenX = (inNDC.x + 1.0f) * 0.5f * p_screenWidth;
			float screenY = (1.0f - inNDC.y) * 0.5f * p_screenHeight;

			return ScreenCoords{
				.xy = glm::vec2(screenX, screenY),
				.ndcZ = inNDC.z
			};
		};
	};

	// Edge struct 
	struct Edge {
		static const int stepX = 4;
		static const int stepY = 1;

		glm::vec4 oneStepX;
		glm::vec4 oneStepY;

		glm::vec4 init(
			const glm::vec2& v0,
			const glm::vec2& v1,
			const glm::vec2& origin)
		{
			float A = v0.y - v1.y;
			float B = v1.x - v0.x;
			float C = v0.x * v1.y - v0.y * v1.x;

			oneStepX = glm::vec4(A * stepX);
			oneStepY = glm::vec4(B * stepY);

			glm::vec4 x(
				origin.x,
				origin.x + 1.0f,
				origin.x + 2.0f,
				origin.x + 3.0f
			);

			glm::vec4 y(origin.y);

			return A * x + B * y + C;
		}
	};

	struct ClippedPolygon {
		std::array<glm::vec4, 7> vertices;
		uint32_t count;
	};

	namespace clipper {
		inline float clipLeft(const glm::vec4& v)
		{
			return v.x + v.w;
		}

		inline float clipRight(const glm::vec4& v)
		{
			return v.w - v.x;
		}

		inline float clipBottom(const glm::vec4& v)
		{
			return v.y + v.w;
		}

		inline float clipTop(const glm::vec4& v)
		{
			return v.w - v.y;
		}

		inline float clipNear(const glm::vec4& v)
		{
			return v.z + v.w;
		}

		inline float clipFar(const glm::vec4& v)
		{
			return v.w - v.z;
		}
	}

	using PlaneFn = float (*)(const glm::vec4&);

	inline const std::array<PlaneFn, 6> planes = {
		clipper::clipLeft,
		clipper::clipRight,
		clipper::clipBottom,
		clipper::clipTop,
		clipper::clipNear,
		clipper::clipFar
	};

	inline void clipPolygon(
		const ClippedPolygon& input,
		ClippedPolygon& output,
		PlaneFn plane)
	{
		output.count = 0;

		if (input.count == 0)
			return;

		for (uint32_t i = 0; i < input.count; ++i)
		{
			const glm::vec4& current =
				input.vertices[i];

			const glm::vec4& next =
				input.vertices[(i + 1) % input.count];

			const float currentDist = plane(current);
			const float nextDist = plane(next);

			const bool currentInside = currentDist >= 0.0f;
			const bool nextInside = nextDist >= 0.0f;

			if (currentInside && nextInside)
			{
				// Both inside.
				output.vertices[output.count++] = next;
			}
			else if (currentInside && !nextInside)
			{
				// Leaving the clipping region.
				const float t =
					currentDist / (currentDist - nextDist);

				output.vertices[output.count++] =
					current + t * (next - current);
			}
			else if (!currentInside && nextInside)
			{
				// Entering the clipping region.
				const float t =
					currentDist / (currentDist - nextDist);

				output.vertices[output.count++] =
					current + t * (next - current);

				output.vertices[output.count++] = next;
			}
		}
	}


	inline ClippedPolygon clipTriangle(
		const glm::vec4& v0,
		const glm::vec4& v1,
		const glm::vec4& v2)
	{
		ClippedPolygon a;
		ClippedPolygon b;

		a.vertices[0] = v0;
		a.vertices[1] = v1;
		a.vertices[2] = v2;
		a.count = 3;

		for (PlaneFn plane : planes)
		{
			clipPolygon(a, b, plane);

			if (b.count == 0)
			{
				a.count = 0;
				break;
			}

			std::swap(a, b);
		}

		return a;
	}

	struct Vertex {
		Vertex(glm::vec3 p_pos) : 
			pos(p_pos)
		{
			
		}

		glm::vec3 pos;
		glm::vec2 texCoords; // [LEAVE OFF -> MAP TEXTURES, TILE RENDERER INTO THREADED WORKER JOBS]
	};

	struct GeometryBuffer {

		GeometryBuffer(std::vector<Vertex> p_vertices, std::vector<int32_t> p_indices): 
			vertices(std::move(p_vertices)), indices(std::move(p_indices))
		{
			std::cout << "Constructed geometry buffer\n";
		};

		enum class PrimitiveType {
			// 2D
			Triangle, FullscreenQuad, 
			// 3D
			Cube
		};

		static GeometryBuffer buildPrimitive(PrimitiveType primitiveType) {
			switch (primitiveType) {
			case(PrimitiveType::Triangle): {
				return GeometryBuffer({
					Vertex(glm::vec3(0.0f, 0.5f, 0.0f)), // Vertex 0: Top
					Vertex(glm::vec3(-0.5f, -0.5f, 0.0f)),  // Vertex 1: Bottom left
					Vertex(glm::vec3(0.5f, -0.5f, 0.0f)), // Vertex 2: Bottom right
					},
					// CCW
					{ 0, 1, 2 }
				);
			}
			case(PrimitiveType::FullscreenQuad): {
				return GeometryBuffer({ 
					Vertex(glm::vec3(-1.0f, -1.0f, 0.0f)), // Vertex 0: Bottom Left
					Vertex(glm::vec3(1.0f, -1.0f, 0.0f)),  // Vertex 1: Bottom Right
					Vertex(glm::vec3(1.0f, 1.0f, 0.0f)), // Vertex 2: Top right
					Vertex(glm::vec3(-1.0f, 1.0f, 0.0f)), // Vertex 3: Top Left
					},
					// CCW
					{
					  0, 1, 2, 
					  0, 2, 3 
					}
				);
			}
			case(PrimitiveType::Cube): {
				return GeometryBuffer({ 
					Vertex(glm::vec3(-0.5, -0.5, -0.5)), // Vertex 0: bottom left back
					Vertex(glm::vec3(0.5, -0.5, -0.5)),  // Vertex 1: bottom right back
					Vertex(glm::vec3(0.5, 0.5, -0.5)), // Vertex 2: top right back
					Vertex(glm::vec3(-0.5, 0.5, -0.5)), // Vertex 3: Top left back
					Vertex(glm::vec3(-0.5, -0.5, 0.5)), // Vertex 4: Botton left front
					Vertex(glm::vec3(0.5, -0.5, 0.5)), // Vertex 5: Bottom right front
					Vertex(glm::vec3(0.5, 0.5, 0.5)), // Vertex 6: Top front right
					Vertex(glm::vec3(-0.5, 0.5, 0.5)), // Vertex 7: Top front Left
					},
					// CCW
					{
						// Back Face
						0, 2, 1,   0, 3, 2,
						// Front Face
						4, 5, 6,   4, 6, 7,
						// Left Face
						4, 7, 3,   4, 3, 0,
						// Right Face
						1, 2, 6,   1, 6, 5,
						// Bottom Face
						4, 0, 1,   4, 1, 5,
						// Top Face
						3, 7, 6,   3, 6, 2
					}
				);
			}
			default: break; 
			}


		}

		std::vector<Vertex> vertices; 
		std::vector<int32_t> indices;
	};
}

class Rasterizer {
public:
	Rasterizer() {
	};

	// Raw Framebuffer
	struct FrameBuffer {
	public:
		FrameBuffer() = default;
		FrameBuffer(uint32_t p_width, uint32_t p_height) {
			width = p_width;
			height = p_height;
			pixels.resize(p_width * p_height);
		}

		// Modifies one pixel at a given x,y texel location
		void putPixel(int32_t x, int32_t y, glm::vec4 rgba) {
			pixels[y * width + x] = pack_rgba(rgba);
		}

		void clear() {
			std::fill(pixels.begin(), pixels.end(), pack_rgba(glm::vec4(0.0f)));
		}

		// getters
		const std::vector<uint32_t>& getPixels() {
			return pixels;
		}

		const uint32_t& getWidth() {
			return width;
		}

		const uint32_t& getHeight() {
			return height;
		}

	private:
		uint32_t pack_rgba(glm::vec4 rgba) {
			uint32_t R = static_cast<uint32_t>(std::clamp(rgba.r, 0.0f, 1.0f) * 255.0f + 0.5f);
			uint32_t G = static_cast<uint32_t>(std::clamp(rgba.g, 0.0f, 1.0f) * 255.0f + 0.5f);
			uint32_t B = static_cast<uint32_t>(std::clamp(rgba.b, 0.0f, 1.0f) * 255.0f + 0.5f);
			uint32_t A = static_cast<uint32_t>(std::clamp(rgba.a, 0.0f, 1.0f) * 255.0f + 0.5f);

			return (R << 24) | (G << 16) | (B << 8) | A;
		}

		int width = INT32_MAX;
		int height = INT32_MAX;

		std::vector<uint32_t> pixels;
	};

	void addDraw(rendering_structs::GeometryBuffer gb) {
		drawList.push_back(std::move(gb));
	};

	// Some logical issue going on here, weird ass output [LEAVE OFF]
	void draw(uint32_t& frameNum, profiling::Profiler& profiler) {
		using CamMVP = rendering_structs::MVP;

		// DEBUG COUNTERS
		// Triangles
		uint64_t triangleInCount = 0;
		uint64_t trianglesAfterClipping = 0;
		uint64_t triangleCount = 0;
		// raster pixel counts
		uint64_t rasterRowCount = 0;
		uint64_t rasterQuadCount = 0;
		uint64_t rasterLaneCount = 0;
		
		uint64_t insidePixelCount = 0;
		uint64_t depthPassCount = 0;
		uint64_t framebufferWriteCount = 0;

		profiler.begin("Frame + depth buffer clear");
		framebuffer.clear();
		// Clear depth buffer too
		std::fill(depthBuffer.begin(), depthBuffer.end(), 1.0f);
		profiler.end();

		camera.rotateCam_Orbit(frameNum / 0.02f);

		// Do some sort of coverage checking -> bounding box
		uint32_t fbWidth = framebuffer.getWidth();
		uint32_t fbHeight = framebuffer.getHeight();

		// Bottleneck is in here, continue profiling
		for (auto& draw : drawList) {
			for (int i = 0; i < draw.indices.size(); i += 3) {

				triangleInCount++;

				profiler.begin("vertices to clipped poly");

				glm::vec4 c0 =
					camera.toClip(draw.vertices[draw.indices[i]].pos);

				glm::vec4 c1 =
					camera.toClip(draw.vertices[draw.indices[i + 1]].pos);

				glm::vec4 c2 =
					camera.toClip(draw.vertices[draw.indices[i + 2]].pos);

				rendering_structs::ClippedPolygon clipped =
					rendering_structs::clipTriangle(c0, c1, c2);

				profiler.end();


				if (clipped.count > 0)
					trianglesAfterClipping++;


				profiler.begin("clipped poly loop");

				for (size_t j = 1; j + 1 < clipped.count; ++j) {

					profiler.begin("clipped poly to screen tri");

					glm::vec4 ndc0 =
						clipped.vertices[0] / clipped.vertices[0].w;

					glm::vec4 ndc1 =
						clipped.vertices[j] / clipped.vertices[j].w;

					glm::vec4 ndc2 =
						clipped.vertices[j + 1] / clipped.vertices[j + 1].w;

					auto v0 = CamMVP::toScreenCoords(
						ndc0,
						fbWidth,
						fbHeight
					);

					auto v1 = CamMVP::toScreenCoords(
						ndc1,
						fbWidth,
						fbHeight
					);

					auto v2 = CamMVP::toScreenCoords(
						ndc2,
						fbWidth,
						fbHeight
					);

					glm::vec2 bbMin(
						std::min({ v0.xy.x, v1.xy.x, v2.xy.x }),
						std::min({ v0.xy.y, v1.xy.y, v2.xy.y })
					);

					glm::vec2 bbMax(
						std::max({ v0.xy.x, v1.xy.x, v2.xy.x }),
						std::max({ v0.xy.y, v1.xy.y, v2.xy.y })
					);

					std::array<CamMVP::ScreenCoords, 3> triangle = {
						v0, v1, v2
					};

					triangleCount++;

					profiler.end();

					profiler.begin("triangle setup");

					int xMin =
						std::max(0, (int)std::ceil(bbMin.x));

					int yMin =
						std::max(0, (int)std::ceil(bbMin.y));

					int xMax =
						std::min(
							(int)fbWidth - 1,
							(int)std::floor(bbMax.x)
						);

					int yMax =
						std::min(
							(int)fbHeight - 1,
							(int)std::floor(bbMax.y)
						);

					if (xMin > xMax || yMin > yMax) {
						profiler.end();
						continue;
					}

					rendering_structs::Edge e0, e1, e2;

					glm::vec2 originPos =
						glm::vec2(
							xMin + 0.5f,
							yMin + 0.5f
						);

					glm::vec4 w0_row =
						e0.init(v1.xy, v2.xy, originPos);

					glm::vec4 w1_row =
						e1.init(v2.xy, v0.xy, originPos);

					glm::vec4 w2_row =
						e2.init(v0.xy, v1.xy, originPos);

					float area =
						(v1.xy.x - v0.xy.x) *
						(v2.xy.y - v0.xy.y)
						-
						(v1.xy.y - v0.xy.y) *
						(v2.xy.x - v0.xy.x);

					profiler.end();


					profiler.begin("triangle rasterization");

					for (int y = yMin; y <= yMax; ++y) {

						rasterRowCount++;

						glm::vec4 w0 = w0_row;
						glm::vec4 w1 = w1_row;
						glm::vec4 w2 = w2_row;

						for (int x = xMin; x <= xMax; x += 4) {

							rasterQuadCount++;
							rasterLaneCount += 4;

							glm::bvec4 inside =
								glm::greaterThanEqual(
									w0,
									glm::vec4(0.0f)
								) &
								glm::greaterThanEqual(
									w1,
									glm::vec4(0.0f)
								) &
								glm::greaterThanEqual(
									w2,
									glm::vec4(0.0f)
								);

							if (inside.x ||
								inside.y ||
								inside.z ||
								inside.w)
							{
								glm::vec4 z =
									(
										w0 * triangle[0].ndcZ +
										w1 * triangle[1].ndcZ +
										w2 * triangle[2].ndcZ
										) / area;

								for (int lane = 0; lane < 4; ++lane) {

									int pixelX = x + lane;

									if (!inside[lane])
										continue;

									insidePixelCount++;

									if (pixelX > xMax ||
										pixelX >= (int)fbWidth)
										continue;

									size_t index =
										y * fbWidth + pixelX;

									if (z[lane] < depthBuffer[index]) {

										depthBuffer[index] = z[lane];
										depthPassCount++;

										framebuffer.putPixel(
											pixelX,
											y,
											glm::vec4(1.0f)
										);

										framebufferWriteCount++;
									}
								}
							}

							// ALWAYS advance to the next 4 pixels.
							w0 += e0.oneStepX;
							w1 += e1.oneStepX;
							w2 += e2.oneStepX;
						}

						w0_row += e0.oneStepY;
						w1_row += e1.oneStepY;
						w2_row += e2.oneStepY;
					}

					profiler.end(); // triangle rasterization
				}

				profiler.end(); // clipped poly loop
			}
		std::cout
			<< "Input triangles:       " << triangleInCount << '\n'
			<< "After clipping:        " << trianglesAfterClipping << '\n'
			<< "Screen triangles:      " << triangleCount << '\n'
			<< "Raster rows:           " << rasterRowCount << '\n'
			<< "Raster quads:          " << rasterQuadCount << '\n'
			<< "Raster lanes:          " << rasterLaneCount << '\n'
			<< "Inside pixels:         " << insidePixelCount << '\n'
			<< "Depth passes:          " << depthPassCount << '\n'
			<< "Framebuffer writes:    " << framebufferWriteCount << '\n';
		}
	};

	void init(uint32_t width, uint32_t height) {
		framebuffer = FrameBuffer(width, height);
		depthBuffer = std::vector<float>(width * height, 1.0);

		// Init camera here for testing 
		camera.model = glm::mat4(1.0f);
		camera.view = glm::lookAt(
			glm::vec3(0.0f, 0.0f, 3.0f), // camera position
			glm::vec3(0.0f, 0.0f, 0.0f), // looking at cube
			glm::vec3(0.0f, 1.0f, 0.0f)  // up
		);

		camera.proj = glm::perspective(
			glm::radians(60.0f),
			float(framebuffer.getWidth()) / float(framebuffer.getHeight()),
			0.1f,
			100.0f
		);
	};

	// Getters
	const std::vector<uint32_t>& framebufferData() {
		return framebuffer.getPixels();
	};

private:
	rendering_structs::MVP camera; 
	FrameBuffer framebuffer;

	// GEOMETRY BUFFERS
	std::vector<rendering_structs::GeometryBuffer> drawList;
	
	// DEPTH BUFFER
	std::vector<float> depthBuffer;
};