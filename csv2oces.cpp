/*
 * Read the CSV files that could be input provided by a biologist, and output an OCES file.
 */

#include <iostream>
#include <string>

import oces.reader;
import oces.writer;

int main (int argc, char** argv)
{
    if (argc < 2) {
        std::cout << "Usage: " << argv[0] << " path/to/oces_file_eye/ommatidia.csv\n--\n"
                  << "Reads CSV files and output OCES file (gltf).\n";
        return -1;
    }

    std::string filename (argv[1]);

    oces::csv_reader reader;
    reader.read (filename);

    // Verify
    oces::writer::csv::write (reader.eye, "./test");

    //wrt.write_gltf (*(reader.get_eye()), reader.filename_oces);
    oces::writer::gltf::write (*(reader.get_eye()), "./test.gltf");
}
