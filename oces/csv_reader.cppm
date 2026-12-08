// -*- C++ -*-
module;

#include <iostream>
#include <fstream>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <string>

export module oces.csv_reader;

import sm.util;

export import oces.eye;
export import oces.hexeye;

export namespace oces
{
    /*
     * Reader for structured CSV files defining a OCES eye
     *
     * We *could* have a base class for oces::reader and oces::csv_reader. I'll implement this and
     * see if that is a good idea.
     */
    struct csv_reader
    {
        // The file name of one of the CSV files (any?)
        std::string filename;

        // The filename base created from filename
        std::string filename_base;

        // Specific CSV filenames. Created from filename_base plus an appropriate suffix
        std::string filename_eye;
        std::string filename_ommatidia;
        std::string filename_rhabdomes;

        // For output. The gltf filename constructed from filename_base and ".gltf"
        std::string filename_oces;

        // Original eye as read from the glTF OCES file
        oces::eye eye;

        // (Optional) Hex-equivalent eye and its associated hexgrid
        oces::hexeye<float> heye;

        // Set true if this->eye has been replaced with the hex equivalent eye (via setup_hexeye())
        bool eye_is_hex = false;

        // set true to ignore any mirrors while reading
        bool ignore_mirrors = false;

        // Set true after the OCES file has been read
        bool read_success = false;

        csv_reader() {}

        csv_reader (const std::string& _filename, const bool& _ignore_mirrors = false)
        {
            this->filename = _filename;
            this->ignore_mirrors = _ignore_mirrors;
            this->read();
            this->postprocess();
        }

        void read (const std::string& _filename)
        {
            this->filename = _filename;
            this->read();
            this->postprocess();
        }

        // Get a pointer to the main eye
        oces::eye* get_eye()
        {
            if (this->eye_is_hex == true) {
                return &this->heye.eye;
            } else {
                return &this->eye;
            }
        }

    private:
        // Stats etc to be computed after reading
        void postprocess() { this->eye.postprocess(); }

        // After reading the eye, you can call this to set up the hexeye
        void setup_hexeye (const float iod_mult = 1.0f)
        {
            if (this->read_success == false) {
                std::cerr << "OCES eye has not been read, so can't setup hex-equivalent. Returning.\n";
                return;
            }

            // Optional hex-equivalent eye
            heye.init (this->eye, iod_mult);
            if (heye.eye.ready == false) {
                std::cerr << "OCES eye did not convert to a hex-equivalent. Returning.\n";
                return;
            }

            this->eye_is_hex = true;
        }

        void read()
        {
            // Add CSV reading

            this->read_success = true;
        }

        void read_eye_csv_property_section_line (const std::string& line)
        {
            if (line.find ("Property") == 0) { return; } // ignore header

            // Tokenize line
            std::vector<std::string> tokens = sm::util::string_to_vector (line, ",");
            if (tokens.size() != 3) { // Note hardcoded format. 3 columns expected; Property,Type,Uncertainty
                throw std::runtime_error ("read_eye_csv_property_section_line: incorrect number of cols (expect 3)");
            }
            if (tokens[0] == "position") {
                this->eye.prop_types.position = oces::string_to_property_type (tokens[1]);
                this->eye.meas_uncertainty.position = std::stof (tokens[2]);
            } else if (tokens[0] == "orientation") {
                this->eye.prop_types.orientation = oces::string_to_property_type (tokens[1]);
                this->eye.meas_uncertainty.orientation = std::stof (tokens[2]);
            } else if (tokens[0] == "diameter") {
                this->eye.prop_types.diameter = oces::string_to_property_type (tokens[1]);
                this->eye.meas_uncertainty.diameter = std::stof (tokens[2]);
            } else if (tokens[0] == "focal_offset") {
                this->eye.prop_types.focal_offset = oces::string_to_property_type (tokens[1]);
                this->eye.meas_uncertainty.focal_offset = std::stof (tokens[2]);
            } else if (tokens[0] == "acceptance_angle") {
                this->eye.prop_types.acceptance_angle = oces::string_to_property_type (tokens[1]);
                this->eye.meas_uncertainty.acceptance_angle = std::stof (tokens[2]);
            } else if (tokens[0] == "most_responsive_wavelength") {
                this->eye.prop_types.most_responsive_wavelength = oces::string_to_property_type (tokens[1]);
                this->eye.meas_uncertainty.most_responsive_wavelength = std::stof (tokens[2]);
            }
        }

        void read_eye_csv_mirror_section_line (const std::string& line)
        {
            if (line.find ("Mirror_param") == 0) { return; } // ignore header

            std::vector<std::string> tokens = sm::util::string_to_vector (line, ",");
            if (tokens.size() != 2) { // Note hardcoded format. 2 columns expected; Mirror_param,value
                throw std::runtime_error ("read_eye_csv_mirror_section_line: incorrect number of cols (expect 2)");
            }

            if (this->eye.mirrorplanes.empty()) {
                oces::plane p;
                this->eye.mirrorplanes.push_back (p);
            }
            if (tokens[0] == "mirrorplane_0_origin") {
                this->eye.mirrorplanes[0].origin.set_from_str (tokens[1], " ");
            } else if (tokens[0] == "mirrorplane_0_normal") {
                this->eye.mirrorplanes[0].normal.set_from_str (tokens[1], " ");
            }
        }

        // Read the eye/metadata table from a file like input_eye.csv
        void read_eye_csv (const std::string& filename)
        {
            std::cout << "read " << filename << std::endl;
            std::ifstream fin (filename.c_str(), std::ios::in);
            std::string line = {};
            bool in_property_section = true; // The file has a 'property section' then a 'mirror section'
            if (fin.is_open()) {
                while (getline (fin, line)) {
                    if (in_property_section) {
                        if (line.empty()) {
                            in_property_section = false;
                        } else {
                            this->read_eye_csv_property_section_line (line);
                        }
                    } else { // in mirror section
                        this->read_eye_csv_mirror_section_line (line);
                    }
                }
            } else {
                throw std::runtime_error ("Failed to read eye.csv file");
            }

        }

        // Read the ommatidia table from a file like input_ommatidia.csv
        void read_ommatidia_csv (const std::string& filename)
        {
            std::cout << "read " << filename << std::endl;
        }

        // Read the rhabdome/photoreceptor table from a file like input_rhabdomes.csv
        void read_rhabdomes_csv (const std::string& filename)
        {
            std::cout << "read " << filename << std::endl;
        }
    };

} // namespace oces
