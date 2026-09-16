#pragma once

#include <iostream>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <sys/syscall.h>
#endif

#include <stdio.h>

// MACRO DEF
#define USE_TEXT_PROFILER 0;
#define USE_COUT_DEBUG 0;

#define PROFILE_CONCAT_IMPL(a, b) a##b
#define PROFILE_CONCAT(a, b) PROFILE_CONCAT_IMPL(a, b)

#define PROFILE_SCOPE_TEXT(profiler, name) \
    profiling::ProfileScope \
    PROFILE_CONCAT(profileScope_, __LINE__)(profiler, name)

#define PROFILE_SCOPE(profiler, name) \
    profiling::chromium_trace::ProfileScope \
    PROFILE_CONCAT(profileScope_, __LINE__)(profiler, name)

namespace profiling {
    using ProfileLabel = std::string;

    struct IndividualProfile {
        ProfileLabel label;

        std::chrono::high_resolution_clock::time_point startTime;
        float durationMS = 0.0f;

        std::vector<IndividualProfile> children;

        IndividualProfile(ProfileLabel p_label)
            : label(std::move(p_label)),
            startTime(std::chrono::high_resolution_clock::now())
        {
        }

        void end() {
            auto endTime = std::chrono::high_resolution_clock::now();

            durationMS =
                std::chrono::duration<float, std::milli>(
                    endTime - startTime
                ).count();
        }

        void log(size_t depth = 0) const {
            std::cout
                << std::string(depth * 2, ' ')
                << label
                << ": "
                << durationMS
                << " ms\n";

            for (const auto& child : children)
                child.log(depth + 1);
        }
    };


    struct Profiler {
    public:

        void begin(ProfileLabel label) {
            IndividualProfile profile(std::move(label));

            if (profileStack.empty()) {
                profiles.push_back(std::move(profile));
                profileStack.push_back(&profiles.back());
            }
            else {
                auto* parent = profileStack.back();

                parent->children.push_back(std::move(profile));
                profileStack.push_back(&parent->children.back());
            }
        }

        void end() {
            if (profileStack.empty())
                return;

            auto* profile = profileStack.back();

            profile->end();

            profileStack.pop_back();
        }

        void log() const {
            for (const auto& profile : profiles)
                profile.log();
        }

    private:
        std::vector<IndividualProfile> profiles;

        // Stack of currently active profiles
        std::vector<IndividualProfile*> profileStack;
    };

    class ProfileScope {
    public:
        ProfileScope(Profiler& profiler, std::string label)
            : profiler(profiler)
        {
            profiler.begin(std::move(label));
        }

        ~ProfileScope() {
            profiler.end();
        }

    private:
        Profiler& profiler;
    };

    namespace chromium_trace {
        using Clock = std::chrono::steady_clock;

        struct ProfileEvent {
            std::string name = "__blank__func";

            uint64_t startUS = 0;
            uint64_t durationUS = 0;

            uint32_t pid = 0;
            uint64_t tid = 0;
        };

        class Profiler {
        public:

            void begin(std::string label) {
                ActiveProfile profile;

                profile.name = std::move(label);
                profile.start = Clock::now();

                profileStack.push_back(std::move(profile));
            }


            void end() {
                if (profileStack.empty())
                    return;

                auto end = Clock::now();

                ActiveProfile profile = std::move(profileStack.back());
                profileStack.pop_back();

                const auto startUS =
                    std::chrono::duration_cast<std::chrono::microseconds>(
                        profile.start.time_since_epoch()
                    ).count();

                const auto durationUS =
                    std::chrono::duration_cast<std::chrono::microseconds>(
                        end - profile.start
                    ).count();

                events.push_back({
                    std::move(profile.name),
                    static_cast<uint64_t>(startUS),
                    static_cast<uint64_t>(durationUS),
                    getProcessID(),
                    getThreadID()
                    });
            }


            void clear() {
                events.clear();
            }


            void writeChromeTrace(const std::string& filename) const {
                std::ofstream file(filename);

                file << "{\n";
                file << "  \"traceEvents\": [\n";

                for (size_t i = 0; i < events.size(); ++i) {
                    const auto& event = events[i];

                    file << "    {\n";

                    file << "      \"name\": \""
                        << escapeJSON(event.name)
                        << "\",\n";

                    file << "      \"cat\": \"CPU\",\n";
                    file << "      \"ph\": \"X\",\n";

                    file << "      \"ts\": "
                        << event.startUS
                        << ",\n";

                    file << "      \"dur\": "
                        << event.durationUS
                        << ",\n";

                    file << "      \"pid\": "
                        << event.pid
                        << ",\n";

                    file << "      \"tid\": "
                        << event.tid
                        << "\n";

                    file << "    }";

                    if (i + 1 < events.size())
                        file << ",";

                    file << "\n";
                }

                file << "  ]\n";
                file << "}\n";
            }


        private:

            struct ActiveProfile {
                std::string name;
                Clock::time_point start;
            };

            std::vector<ProfileEvent> events;
            std::vector<ActiveProfile> profileStack;


            static uint32_t getProcessID() {
#ifdef _WIN32
                return static_cast<uint32_t>(GetCurrentProcessId());
#else
                return static_cast<uint32_t>(getpid());
#endif
            }


            static uint64_t getThreadID() {
#ifdef _WIN32
                return static_cast<uint64_t>(GetCurrentThreadId());
#else
                return static_cast<uint64_t>(
                    syscall(SYS_gettid)
                    );
#endif
            }


            static std::string escapeJSON(const std::string& str) {
                std::string result;
                result.reserve(str.size());

                for (char c : str) {
                    switch (c) {
                    case '\"': result += "\\\""; break;
                    case '\\': result += "\\\\"; break;
                    case '\n': result += "\\n"; break;
                    case '\r': result += "\\r"; break;
                    case '\t': result += "\\t"; break;
                    default:   result += c; break;
                    }
                }

                return result;
            }
        };

        class ProfileScope {
        public:
            ProfileScope(Profiler& profiler, std::string label)
                : profiler(profiler)
            {
                profiler.begin(std::move(label));
            }

            ~ProfileScope() {
                profiler.end();
            }

        private:
            Profiler& profiler;
        };
    };
}