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

    oces::reader oces_reader (filename);

    std::string filebase = filename;
    local::stripFileSuffix (filebase);

    oces::csv::write (oces_reader.eye, filebase);
    std::cout << "Wrote CSV files using file basename " << filebase << std::endl;

    if (oces_reader.eye.head_mesh.empty() == false) {
        oces::gltf::write_head (oces_reader.eye, filebase + "_head.gltf");
        std::cout << "Wrote head glTF file " << filebase + "_head.gltf" << std::endl;
    }

    return 0;
}
