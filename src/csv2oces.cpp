/*
 * Read the CSV files that could be input provided by a biologist, and output an OCES file.
 */

#include <iostream>
#include <string>
#define ARGS_NOEXCEPT 1
#include <args/args.hxx> // github.com/Taywee/args

import oces.reader;
import oces.writer;

int main (int argc, char** argv)
{
    args::ArgumentParser ap ("csv2oces", "Reads CSV files and outputs an OCES file (gltf)");
    args::ValueFlag<std::string> a_fname (ap, "filepath", "path/to/ocesfile_metadta.csv", {'f'});
    ap.ParseCLI (argc, argv);

    std::string filename = "";
    if (a_fname) {
        filename = args::get (a_fname);
    } else {
        std::cerr << ap;
        return -1;
    }

    oces::csv::reader reader;
    reader.read (filename);
    oces::write (*(reader.get_eye()), reader.filename_oces);
}
