#pragma once

#include <iostream>
#include <chrono>

#include <stdio.h>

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
        {}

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

}