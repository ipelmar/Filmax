// Offline only. Build against the pinned OpenFilm core documented in THIRD_PARTY.md.
#include "core/film_model.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <future>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {

constexpr int size = 49;

// Bake the auto-balanced 5219-to-2383 chain over DaVinci Wide Gamut / Intermediate.
void bake(const openfilm::FilmModel& model, std::ostream& output) {
    std::vector<std::future<std::vector<float>>> slices;
    for (int blue = 0; blue < size; ++blue) {
        slices.push_back(std::async(std::launch::async, [&model, blue] {
            std::vector<float> slice;
            slice.reserve(size*size*3);
            for (int green = 0; green < size; ++green) {
                for (int red = 0; red < size; ++red) {
                    const double step = 1.0/(size - 1);
                    const auto rgb = model.evaluate({red*step, green*step, blue*step}, {});
                    for (double channel : rgb) {
                        if (!std::isfinite(channel)) throw std::runtime_error("Non-finite stock sample");
                        slice.push_back(static_cast<float>(channel));
                    }
                }
            }
            return slice;
        }));
    }

    const auto inputMatrix = openfilm::mul(openfilm::inverse(openfilm::rgbToXyz(openfilm::kDaVinciWideGamut)),
                                           openfilm::rgbToXyz(openfilm::kRec709));
    output << "// Generated from OpenFilm. See THIRD_PARTY.md.\n"
           << "constexpr int cubeSize = " << size << ";\n"
           << std::scientific << std::setprecision(8)
           << "constexpr float inputMatrix[3][3] = {\n";
    for (const auto& row : inputMatrix) {
        output << "{";
        for (double coefficient : row) output << coefficient << "f,";
        output << "},\n";
    }
    output << "};\nconstexpr float cube[] = {\n";
    for (auto& future : slices) {
        const auto slice = future.get();
        for (std::size_t i = 0; i < slice.size(); i += 3)
            output << slice[i] << "f," << slice[i+1] << "f," << slice[i+2] << "f,\n";
    }
    output << "};\n";
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 4) throw std::runtime_error("Usage: bake_openfilm DATA_DIR REC2020_COEFF OUTPUT_INC");
        const auto resources = openfilm::FilmResources::load(argv[1], argv[2]);
        const openfilm::FilmModel model(resources, {"kodak-5219-type", "kodak-2383-type", 0.5});
        std::ofstream output(argv[3]);
        bake(model, output);
        if (!output.flush()) throw std::runtime_error("Could not write stock table");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
