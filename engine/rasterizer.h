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


	// Sutherland-Hodgman polygon clipping 
	// -> can probably be self contained in a namespace, high level organization doesn't matter much rn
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

		glm::vec3 pos; // Model-space pos
		glm::vec2 texCoords; // UV
	};

	// Core rendering primitives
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

	struct Transform {
		glm::vec3 position{ 0.0f };
		glm::vec3 rotation{ 0.0f };
		glm::vec3 scale{ 1.0f };

		glm::mat4 matrix() const {
			glm::mat4 result{ 1.0f };

			result = glm::translate(result, position);
			result = glm::rotate(result, rotation.x, glm::vec3(1, 0, 0));
			result = glm::rotate(result, rotation.y, glm::vec3(0, 1, 0));
			result = glm::rotate(result, rotation.z, glm::vec3(0, 0, 1));
			result = glm::scale(result, scale);

			return result;
		}
	};

	// Raw draw texture
	struct TextureRaw {
		// 8 bit depth RGBA, add different formats later maybe to optimize shit like grayscale textures
		std::vector<uint32_t> pixels;
	};

	// Combined mesh buffer + lightweight "descriptors"(transform and texture)
	struct RenderObject {
		RenderObject(
			GeometryBuffer p_geoBuffer, 
			uint32_t p_textureID = UINT32_MAX,
			uint32_t p_transformID = UINT32_MAX 
		): geoBuffer(p_geoBuffer), textureID(p_textureID), transformID(p_transformID) {
			#if USE_COUT_DEBUG
			std::cout << "Created render object:\n"
				<< "texture ID : " << p_textureID << "\n",
				<< "transform ID : " << p_transformID << "\n";
			#endif
		}

		// IDs to descriptor storage vectors
		uint32_t textureID; 
		uint32_t transformID; 
		
		GeometryBuffer geoBuffer; 
	};
}

class Rasterizer {
public:
	using CamMVP = rendering_structs::MVP;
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

	struct DebugCounters {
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
		uint64_t depthFailCount = 0;
		uint64_t framebufferWriteCount = 0;
	};

	// Adds a geometry buffer to the 
	void addDraw(
		rendering_structs::GeometryBuffer gb,
		uint32_t textureID = UINT32_MAX, 
		uint32_t transformID = UINT32_MAX
	) {
		rendering_structs::RenderObject ro(gb, textureID, transformID);

		drawList.push_back(std::move(gb));
	};

	// Some logical issue going on here, weird ass output [LEAVE OFF]
	void draw(uint32_t& frameNum, profiling::Profiler& profiler, profiling::chromium_trace::Profiler& trace_profiler) {
		DebugCounters dbgCounters = {};

		initDraw(profiler, trace_profiler, frameNum);

		// Draw loop
		for (auto& draw : drawList) {

			// DRAW LIST DEBUG	
			#if USE_COUT_DEBUG
			std::cout
				<< "  draw indices="
				<< draw.indices.size()
				<< " triangles="
				<< draw.indices.size() / 3
				<< " total draws: " << drawList.size() << "\n"
				<< '\n';
			#endif

			rasterizeDraw(
				profiler, trace_profiler,
				dbgCounters,
				draw, 
				framebuffer.getWidth(), framebuffer.getHeight());
		}

			#if USE_COUT_DEBUG
			std::cout
				<< "Input triangles:       " << dbgCounters.triangleInCount << '\n'
				<< "After clipping:        " << dbgCounters.trianglesAfterClipping << '\n'
				<< "Screen triangles:      " << dbgCounters.triangleCount << '\n'
				<< "Raster rows:           " << dbgCounters.rasterRowCount << '\n'
				<< "Raster quads:          " << dbgCounters.rasterQuadCount << '\n'
				<< "Raster lanes:          " << dbgCounters.rasterLaneCount << '\n'
				<< "Inside pixels:         " << dbgCounters.insidePixelCount << '\n'
				<< "Depth passes:          " << dbgCounters.depthPassCount << '\n'
				<< "Framebuffer writes:    " << dbgCounters.framebufferWriteCount << '\n'
				<< "Depth Fail Count:	   " << dbgCounters.depthFailCount << "\n";
			#endif
	};

	// Fills framebuffer and depth buffer arrays, creates basic camera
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
	void initDraw(profiling::Profiler& profiler, profiling::chromium_trace::Profiler& trace_profiler, uint32_t frameNum) {
		{
			#if USE_TEXT_PROFILER
			PROFILE_SCOPE_TEXT(profiler, "Frame + depth buffer clear");
			#endif	

			framebuffer.clear();
			// Clear depth buffer too
			std::fill(depthBuffer.begin(), depthBuffer.end(), 1.0f);
		}

		camera.rotateCam_Orbit(10);
	}

	void rasterizeDraw(
		profiling::Profiler& profiler, 
		profiling::chromium_trace::Profiler& trace_profiler,
		DebugCounters& dbgCounters, 
		const rendering_structs::RenderObject& draw,
		uint32_t fbWidth, uint32_t fbHeight
	) {
		for (int i = 0; i < draw.geoBuffer.indices.size(); i += 3) {

			#if USE_COUT_DEBUG
			dbgCounters.triangleInCount++; // dbgCounters to all of these, theyre struct wrapped
			#endif

			rendering_structs::ClippedPolygon clippedTriangle = transformAndClipTriangle(
				profiler, trace_profiler, 
				dbgCounters,
				draw.geoBuffer, i
			);

			{
			#if USE_TEXT_PROFILE
			PROFILE_SCOPE_TEXT(profiler, "Entire triangle loop");
			#endif

				for (size_t j = 1; j + 1 < clippedTriangle.count; ++j) {

					// Bounding box variables
					int xMin = 0, yMin = 0, xMax = 0, yMax = 0;
					glm::vec2 bbMin, bbMax;

					std::array<CamMVP::ScreenCoords, 3> screenTriangle = makeScreenTriangle(
						profiler, trace_profiler, 
						clippedTriangle, j,
						xMin, yMin, xMax, yMax,
						bbMin, bbMax, 
						fbHeight, fbWidth
					);

					#if USE_COUT_DEBUG
					std::cout
						<< "Triangle Z: "
						<< screenTriangle[0].ndcZ << ", "
						<< screenTriangle[1].ndcZ << ", "
						<< screenTriangle[2].ndcZ << '\n';
					#endif

					#if USE_COUT_DEBUG
					dbgCounters.triangleCount++;
					#endif

					glm::vec4 w0_row, w1_row, w2_row;
					float area;
					rendering_structs::Edge e0, e1, e2;

					{
						#if USE_TEXT_DEBUG
						PROFILE_SCOPE_TEXT(profiler, "Raster Triangle set up");
						#endif
						
						xMin =
							std::max(0, (int)std::ceil(bbMin.x));

						yMin =
							std::max(0, (int)std::ceil(bbMin.y));

						xMax =
							std::min(
								(int)fbWidth - 1,
								(int)std::floor(bbMax.x)
							);

						yMax =
							std::min(
								(int)fbHeight - 1,
								(int)std::floor(bbMax.y)
							);

						if (xMin > xMax || yMin > yMax) {
							continue;
						}


						glm::vec2 originPos =
							glm::vec2(
								xMin + 0.5f,
								yMin + 0.5f
							);

						w0_row =
							e0.init(screenTriangle[1].xy, screenTriangle[2].xy, originPos);

						w1_row =
							e1.init(screenTriangle[2].xy, screenTriangle[0].xy, originPos);

						w2_row =
							e2.init(screenTriangle[0].xy, screenTriangle[1].xy, originPos);

						area =
							(screenTriangle[1].xy.x - screenTriangle[0].xy.x) *
							(screenTriangle[2].xy.y - screenTriangle[0].xy.y)
							-
							(screenTriangle[1].xy.y - screenTriangle[0].xy.y) *
							(screenTriangle[2].xy.x - screenTriangle[0].xy.x);
					}


					{
					#if USING_TEXT_PROFILER
					PROFILE_SCOPE_TEXT(profiler, "Rasterization inside bounding box");
					#endif

						for (int y = yMin; y <= yMax; ++y) {

							#if USING_COUT_DEBUG
							dbgCounters.rasterRowCount++;
							#endif

							glm::vec4 w0 = w0_row;
							glm::vec4 w1 = w1_row;
							glm::vec4 w2 = w2_row;

							for (int x = xMin; x <= xMax; x += 4) {

								#if USING_COUT_DEBUG
								dbgCounters.rasterQuadCount++;
								dbgCounters.rasterLaneCount += 4;
								#endif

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
											w0 * screenTriangle[0].ndcZ +
											w1 * screenTriangle[1].ndcZ +
											w2 * screenTriangle[2].ndcZ
											) / area;

									for (int lane = 0; lane < 4; ++lane) {

										int pixelX = x + lane;

										if (pixelX > xMax ||
											pixelX >= (int)fbWidth)
											continue;

										if (!inside[lane])
											continue;

										#if USING_COUT_DEBUG
										dbgCounters.insidePixelCount++;
										#endif

										size_t index =
											y * fbWidth + pixelX;

										// [DEBUG : checks Z : DEPTH BUFFER CURRENT VAL]
										//std::cout
										//	<< "pixel=(" << pixelX << "," << y << ")"
										//	<< "z= " << z[lane]
										//	<< " depth= " << depthBuffer[index]
										//	<< "\n";

										if (z[lane] < depthBuffer[index]) {

											depthBuffer[index] = z[lane];

											#if USING_COUT_DEBUG
											dbgCounters.depthPassCount++;
											#endif

											framebuffer.putPixel(
												pixelX,
												y,
												glm::vec4(1.0f)
											);

											#if USING_COUT_DEBUG
											dbgCounters.framebufferWriteCount++;
											#endif
										}
										else {
											#if USING_COUT_DEBUG
											dbgCounters.depthFailCount++;
											#endif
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
					}
				}

			#if USE_COUT_DEBUG
				std::cout << "End of rasterize\n";
			#endif
			}
		}
	}

	// Clips triangles to frustrum 
	rendering_structs::ClippedPolygon transformAndClipTriangle(
		profiling::Profiler& profiler,
		profiling::chromium_trace::Profiler& trace_profiler,
		DebugCounters& dbgCounters,
		const rendering_structs::GeometryBuffer& draw,
		size_t index
	) {
		// Clip space vertices
		glm::vec4 c0, c1, c2;
		{
			PROFILE_SCOPE_TEXT(profiler, "vertices to clipped poly");
			// profile all of this shit with chrome trace viewer too, debugging should be easy before doing SIMD [LEAVE OFF]
			c0 =
				camera.toClip(draw.vertices[draw.indices[index]].pos);

			c1 =
				camera.toClip(draw.vertices[draw.indices[index + 1]].pos);

			c2 =
				camera.toClip(draw.vertices[draw.indices[index + 2]].pos);
		}

		rendering_structs::ClippedPolygon clipped =
			rendering_structs::clipTriangle(c0, c1, c2);

		#if USE_COUT_DEBUG
		if (clipped.count > 0)
			dbgCounters.trianglesAfterClipping++;
		#endif

		return clipped;
	};

	// Transforms clip space triangles to NDC, then screen space, also sets bounding box
	std::array<CamMVP::ScreenCoords, 3> makeScreenTriangle(
		profiling::Profiler& profiler,
		profiling::chromium_trace::Profiler& trace_profiler,
		rendering_structs::ClippedPolygon& clippedTriangle,
		uint32_t triVertexIdx, 
		int& xMin, int& yMin, int& xMax, int& yMax,
		glm::vec2& bbMin, glm::vec2& bbMax,
		uint32_t fbHeight, 
		uint32_t fbWidth
	) {
		std::array<CamMVP::ScreenCoords, 3> triangle;

		#if USE_TEXT_PROFILER
		PROFILE_SCOPE_TEXT(profiler, "Clipped poly to screen-space triangle");
		#endif

			glm::vec4 ndc0 =
				clippedTriangle.vertices[0] / clippedTriangle.vertices[0].w;

			glm::vec4 ndc1 =
				clippedTriangle.vertices[triVertexIdx] / clippedTriangle.vertices[triVertexIdx].w;

			glm::vec4 ndc2 =
				clippedTriangle.vertices[triVertexIdx + 1] / clippedTriangle.vertices[triVertexIdx + 1].w;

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

			bbMin = glm::vec2(
				std::min({ v0.xy.x, v1.xy.x, v2.xy.x }),
				std::min({ v0.xy.y, v1.xy.y, v2.xy.y })
			);

			bbMax = glm::vec2(
				std::max({ v0.xy.x, v1.xy.x, v2.xy.x }),
				std::max({ v0.xy.y, v1.xy.y, v2.xy.y })
			);

			triangle = {
				v0, v1, v2
			};

			return triangle;
	}

private:
	rendering_structs::MVP camera; 
	FrameBuffer framebuffer;

	// GEOMETRY BUFFERS
	std::vector<rendering_structs::RenderObject> drawList;
	
	// DEPTH BUFFER
	std::vector<float> depthBuffer;
};