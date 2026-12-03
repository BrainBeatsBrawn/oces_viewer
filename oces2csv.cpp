/*
 * Read OCES file and output data to the CSV files that would be input provided by a biologist
 * measuring an eye.
 */

#include <iostream>
#include <string>

import oces.reader;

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

    std::string fileeye = filebase + ".1.csv";
    oces_reader.eye.output_1_csv (fileeye);
    std::cout << "Wrote CSV file 1 " << fileeye << std::endl;

    return 0;
}
