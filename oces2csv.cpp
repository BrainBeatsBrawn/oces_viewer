/*
 * Read OCES file and output data to the CSV files that would be input provided by a biologist
 * measuring an eye.
 */

#include <iostream>
#include <string>

import oces.reader;
import oces.writer;

namespace local
{
    void stripFileSuffix (std::string& unixPath)
    {
        std::string::size_type pos (unixPath.rfind('.'));
        if (pos != std::string::npos) {
            // We have a '.' character
            std::string tmp (unixPath.substr (0, pos));
            if (!tmp.empty()) { unixPath = tmp; }
        }
    }
}

int main (int argc, char** argv)
{
    if (argc < 2) {
        std::cout << "Usage: " << argv[0] << " path/to/oces_file.gltf\n--\n"
                  << "Reads OCES file and writes CSV files.\n";
        return -1;
    }
    std::string filename (argv[1]);

    oces::length_units u = oces::length_units::unset;
    if (argc > 2) {
        u = oces::str_to_length_units (argv[2]);
        if (u == oces::length_units::unset) {
            std::cerr << "Bad units string\n";
            return 1;
        }
        std::cout << "Units string " << argv[2] << " converts to " << oces::length_units_to_str (u) << std::endl;
    }

    oces::reader oces_reader (filename);

    std::string filebase = filename;
    local::stripFileSuffix (filebase);

    oces::csv::write (oces_reader.eye, filebase, u);
    std::cout << "Wrote CSV files using file basename " << filebase << std::endl;

    if (oces_reader.eye.head_mesh.empty() == false) {
        oces::gltf::write_head (oces_reader.eye, filebase + "_head.gltf");
    }

    if (oces_reader.eye.eye_mesh.empty() == false) {
        oces::meshgroup mg = oces_reader.eye.eye_mesh;
        auto sc = sm::mat<float, 4>::identity();
        sc.scale (oces_reader.eye.length_units_to_m_factor());
        mg.transform = sc * mg.transform;
        oces::gltf::write_eye_manifold (mg, filebase + "_eye_mesh.gltf");
    }

    if (oces_reader.eye.mirror_eye_mesh.empty() == false) {
        oces::meshgroup mg = oces_reader.eye.mirror_eye_mesh;
        auto sc = sm::mat<float, 4>::identity();
        sc.scale (oces_reader.eye.length_units_to_m_factor());
        mg.transform = sc * mg.transform;
        oces::gltf::write_eye_manifold (mg, filebase + "_mirror_eye_mesh.gltf");
    }

    return 0;
}
