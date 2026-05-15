#include "cleancam_core/CleanCamMuxer.h"
#include "cleancam_core/CleanCamParser.h"
#include <iostream>
#include <vector>
#include <fstream>

int main() {
    CleanCam::Muxer muxer;
    
    std::cout << "Creating sample.mp4 from scratch..." << std::endl;
    
    if (!muxer.open("sample.mp4")) {
        std::cerr << "Failed to open file for writing!" << std::endl;
        return 1;
    }

    // Simulate writing some "H.264" frames
    // In a real app, these would come from the Camera or an existing file
    std::vector<uint8_t> dummyFrame = {0x00, 0x00, 0x00, 0x01, 0x67, 0x42, 0x00, 0x1f}; // Dummy NALU
    
    for (int i = 0; i < 30; ++i) {
        // Add a frame every 1000 ticks (assuming 30000 timescale = 30fps)
        muxer.addVideoSample(dummyFrame.data(), dummyFrame.size(), 1000, (i == 0));
    }

    muxer.close();
    
    std::cout << "Successfully created sample.mp4" << std::endl;

    // --- Part 2: Merge Demo ---
    std::cout << "\nMerging sample.mp4 with itself to create merged.mp4..." << std::endl;
    
    CleanCam::Parser parser;
    if (parser.parse("sample.mp4")) {
        const auto& samples = parser.getSamples();
        std::cout << "Parsed " << samples.size() << " samples from sample.mp4" << std::endl;

        CleanCam::Muxer mergedMuxer;
        if (mergedMuxer.open("merged.mp4")) {
            std::ifstream source("sample.mp4", std::ios::binary);
            
            // Add samples twice (simulating a merge of two identical clips)
            for (int pass = 0; pass < 2; ++pass) {
                for (const auto& s : samples) {
                    std::vector<uint8_t> buffer(s.size);
                    source.seekg(s.offset, std::ios::beg);
                    source.read(reinterpret_cast<char*>(buffer.data()), s.size);
                    mergedMuxer.addVideoSample(buffer.data(), s.size, s.duration, s.isKeyframe);
                }
            }
            mergedMuxer.close();
            std::cout << "Successfully created merged.mp4 (60 frames total)" << std::endl;
        }
    }

    return 0;
}
