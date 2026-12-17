/*
 * Read OCES file and output data to stdout in compound ray .eye file format
 */

#include <iostream>
#include <string>
#define ARGS_NOEXCEPT 1
#include <args/args.hxx> // github.com/Taywee/args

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
    args::ArgumentParser ap ("csv2oces", "Reads OCES file and writes the compound-ray .eye file.\n"
                             "Also optionally writes a compound-ray file for the hex-equivalent\n"
                             "eye, along with an sm::hexgrid HDF5 file if the -6 option is passed.\n"
                             "Reads OCES file and writes out CSV and glTF files");
    args::ValueFlag<std::string> a_fname (ap, "filepath", "path/to/oces_file.gltf", {'f'});
    args::Flag a_hexy (ap, "hexy", "Output a hex equivalent .heye file", {'6', "hexy"});
    ap.ParseCLI (argc, argv);

    std::string filename = "";
    if (a_fname) {
        filename = args::get (a_fname);
    } else {
        std::cerr << ap;
        return -1;
    }

    oces::reader oces_reader (filename);

    std::string filebase = filename;
    local::stripFileSuffix (filebase);

    std::string fileeye = filebase + ".eye";
    oces::csv::write_compound_ray (oces_reader.eye, fileeye);
    std::cout << "Wrote eye file " << fileeye << std::endl;

    if (argc > 2) {
        std::string harg = std::string(argv[2]);
        if (harg == std::string("-6")) {
            oces_reader.setup_hexeye (1.0f);
            oces_reader.heye.save (filebase);
            std::cout << "Wrote hex-equivalent eye file " << filebase << ".heye" << std::endl;
        }
    }

    return 0;
}
