/*
 * Read the CSV files that could be input provided by a biologist, and output an OCES file.
 */

#include <iostream>
#include <string>

import oces.csv_reader;
import oces.writer;

int main (int argc, char** argv)
{
    if (argc < 3) {
        std::cout << "Usage: " << argv[0] << " path/to/oces_file_eye.csv path/to/oces_file_ommatidia.csv [path/to/oces_file_rhabdomes.csv]\n--\n"
                  << "Reads CSV files and output OCES file (gltf).\n";
        return -1;
    }

    std::string filename1 (argv[1]);
    std::string filename2 (argv[2]);
    std::string filename3 = {};
    if (argc >= 3) { filename3 = argv[3]; }

    std::string filename_eye = {};
    std::string filename_ommatidia = {};
    std::string filename_rhabdomes = {};

    if (filename1.find ("_eye.csv") != std::string::npos) {
        filename_eye = filename1;
    } else if (filename1.find ("_ommatidia.csv") != std::string::npos) {
        filename_ommatidia = filename1;
    } else if (filename1.find ("_rhabdomes.csv") != std::string::npos) {
        filename_rhabdomes = filename1;
    }

    if (filename2.find ("_eye.csv") != std::string::npos) {
        filename_eye = filename2;
    } else if (filename2.find ("_ommatidia.csv") != std::string::npos) {
        filename_ommatidia = filename2;
    } else if (filename2.find ("_rhabdomes.csv") != std::string::npos) {
        filename_rhabdomes = filename2;
    }

    if (filename3.find ("_eye.csv") != std::string::npos) {
        filename_eye = filename3;
    } else if (filename3.find ("_ommatidia.csv") != std::string::npos) {
        filename_ommatidia = filename3;
    } else if (filename3.find ("_rhabdomes.csv") != std::string::npos) {
        filename_rhabdomes = filename3;
    }

    //std::string filename_oces = filename_eye;
    //filename_oces.erase (filename_eye.size() - 8);

    oces::csv_reader reader;
    reader.read (filename_eye);
    //e.read_ommatidia_csv (filename_ommatidia);
    //if (filename_rhabdomes.empty() == false) { e.read_rhabdomes_csv (filename_rhabdomes); }

    oces::writer wrt;
    wrt.write_gltf (*(reader.get_eye()), reader.filename_oces);
}
