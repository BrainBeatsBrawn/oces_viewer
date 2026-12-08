// -*- C++ -*-
module;

#include <iostream>
#include <fstream>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <string>
#include <filesystem>
#include <cmath>

export module oces.csv_reader;

import sm.util;

export import oces.eye;
export import oces.hexeye;

export namespace oces
{
    /*
     * Reader for structured CSV files defining a OCES eye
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

        // File status for each of the filenames above
        std::filesystem::file_status filestatus_eye;
        std::filesystem::file_status filestatus_ommatidia;
        std::filesystem::file_status filestatus_rhabdomes;

        // Header fields for processing ommatidium table
        std::vector<std::string> ommatidium_header;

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

        // We expect client code to pass one of myeye_eye.csv, myeye_ommatidia.csv or
        // myeye_rhabdomes.csv. From the one filename (this->filename) we reconstruct all three
        // filenames.
        void construct_filenames()
        {
            this->filename_base = this->filename;
            if (this->filename.find ("_eye.csv") == this->filename.size() - 8) {
                // filename is an eye file
                this->filename_eye = this->filename;
                this->filename_base.erase (this->filename.size() - 8);
                this->filename_ommatidia = this->filename_base + "_ommatidia.csv";
                this->filename_rhabdomes = this->filename_base + "_rhabdomes.csv";

            } else if (this->filename.find ("_ommatidia.csv") == this->filename.size() - 14) {
                this->filename_ommatidia = this->filename;
                this->filename_base.erase (this->filename.size() - 14);
                this->filename_eye = this->filename_base + "_eye.csv";
                this->filename_rhabdomes = this->filename_base + "_rhabdomes.csv";

            } else if (this->filename.find ("_rhabdomes.csv") == this->filename.size() - 14) {
                this->filename_rhabdomes = this->filename;
                this->filename_base.erase (this->filename.size() - 14);
                this->filename_eye = this->filename_base + "_eye.csv";
                this->filename_ommatidia = this->filename_base + "_ommatidia.csv";
            } else {
                throw std::runtime_error ("Expect *_eye.csv, *_ommatidia.csv or *_rhabdomes.csv files ");
            }

            this->filename_oces = this->filename_base + ".gltf";

            // Get the status of the files
            this->filestatus_eye = std::filesystem::status (this->filename_eye);
            this->filestatus_ommatidia = std::filesystem::status (this->filename_ommatidia);
            this->filestatus_rhabdomes = std::filesystem::status (this->filename_rhabdomes);

            // Need at least these two
            if ((std::filesystem::is_regular_file (this->filestatus_eye)
                 && std::filesystem::is_regular_file (this->filestatus_ommatidia)) == false) {
                throw std::runtime_error ("Need both an _eye.csv file and an _ommatidia.csv file.");
            }
        }

        void read()
        {
            this->construct_filenames();
            this->read_eye_csv();
            this->read_ommatidia_csv();
            if (std::filesystem::is_regular_file (this->filestatus_rhabdomes)) {
                this->read_rhabdomes_csv();
            }
            this->read_success = true;
        }

        // Read the eye/metadata table from a file like input_eye.csv
        void read_eye_csv()
        {
            // std::cout << "read " << this->filename_eye << std::endl;
            std::ifstream fin (this->filename_eye.c_str(), std::ios::in);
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
        void read_ommatidia_csv()
        {
            // std::cout << "read " << filename_ommatidia << std::endl;
            std::ifstream fin (this->filename_ommatidia.c_str(), std::ios::in);
            std::string line = {};
            if (fin.is_open()) {
                while (getline (fin, line)) {
                    this->read_ommatidia_csv_line (line);
                }
            } else {
                throw std::runtime_error ("Failed to read ommatidia.csv file");
            }
        }

        // Read the rhabdome/photoreceptor table from a file like input_rhabdomes.csv
        void read_rhabdomes_csv()
        {
            std::cout << "(writeme) read " << filename_rhabdomes << std::endl;
        }

        void read_eye_csv_property_section_line (const std::string& line)
        {
            // std::cout << "Reading property line " << line << std::endl;
            if (line.find ("Property") == 0) { return; } // ignore header

            // Tokenize line
            std::vector<std::string> tokens = sm::util::string_to_vector (line, ",");
            if (tokens.size() != 3) { // Note hardcoded format. 3 columns expected; Property,Type,Uncertainty
                throw std::runtime_error ("read_eye_csv_property_section_line: incorrect number of cols (expect 3)");
            }
            try {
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
            } catch (const std::exception& e) {
                std::cerr << "Line " << line << " could not be read: " << e.what() << std::endl;
            }
        }

        void read_eye_csv_mirror_section_line (const std::string& line)
        {
            // std::cout << "Reading mirror line " << line << std::endl;
            if (line.find ("Mirror_param") == 0) { return; } // ignore header

            std::vector<std::string> tokens = sm::util::string_to_vector (line, ",");
            if (tokens.size() != 2) { // Note hardcoded format. 2 columns expected; Mirror_param,value
                throw std::runtime_error ("read_eye_csv_mirror_section_line: incorrect number of cols (expect 2)");
            }

            if (this->eye.mirrorplanes.empty()) {
                oces::plane p;
                this->eye.mirrorplanes.push_back (p);
            }
            try {
                if (tokens[0] == "mirrorplane_0_origin") {
                    this->eye.mirrorplanes[0].origin.set_from_str (tokens[1], " ");
                } else if (tokens[0] == "mirrorplane_0_normal") {
                    this->eye.mirrorplanes[0].normal.set_from_str (tokens[1], " ");
                }
            } catch (const std::exception& e) {
                std::cerr << "Line " << line << " could not be read: " << e.what() << std::endl;
            }
        }

        void read_ommatidia_csv_line (const std::string& line)
        {
            // std::cout << "Reading ommatidium line " << line << std::endl;
            if (line.find ("header_line") == 0) {
                // read header for what's coming up
                this->ommatidium_header = sm::util::string_to_vector (line, ",");
            } else {

                // Tokenize line
                std::vector<std::string> tokens = sm::util::string_to_vector (line, ",");

                if (tokens.size() == 0 || tokens.size() != this->ommatidium_header.size()) {
                    throw std::runtime_error ("Malformed ommatidium.csv file");
                }

                try {
                    oces::ommatidium omm;
                    bool have_acceptance_angle = false;
                    bool have_diameter = false;
                    for (std::uint32_t i = 1; i < this->ommatidium_header.size(); ++i) {
                        if (this->ommatidium_header[i] == "ommatidium_index") {
                            omm.id = std::stoul (tokens[i]);
                        } else if (this->ommatidium_header[i] == "position_x") {
                            omm.position[0] = std::stof (tokens[i]);
                        } else if (this->ommatidium_header[i] == "position_y") {
                            omm.position[1] = std::stof (tokens[i]);
                        } else if (this->ommatidium_header[i] == "position_z") {
                            omm.position[2] = std::stof (tokens[i]);
                        } else if (this->ommatidium_header[i] == "orientation_x") {
                            omm.orientation[0] = std::stof (tokens[i]);
                        } else if (this->ommatidium_header[i] == "orientation_y") {
                            omm.orientation[1] = std::stof (tokens[i]);
                        } else if (this->ommatidium_header[i] == "orientation_z") {
                            omm.orientation[2] = std::stof (tokens[i]);
                        } else if (this->ommatidium_header[i] == "acceptance_angle") {
                            omm.acceptance_angle = std::stof (tokens[i]);
                            have_acceptance_angle = true;
                        } else if (this->ommatidium_header[i] == "focal_offset") {
                            omm.focal_offset = std::stof (tokens[i]);
                        } else if (this->ommatidium_header[i] == "diameter") {
                            omm.diameter = std::stof (tokens[i]);
                            have_diameter = true;
                        }
                    }
                    // Construct diameter from acceptance_angle or vice-versa
                    if (have_diameter == true && have_acceptance_angle == false && omm.focal_offset != 0.0f) {
                        omm.acceptance_angle = 2.0f * std::atan2 (omm.diameter / 2.0f, std::abs (omm.focal_offset));
                    } else if (have_diameter == false && have_acceptance_angle == true) {
                        omm.diameter = 2.0f * std::abs (omm.focal_offset) * std::tan (omm.acceptance_angle / 2.0f);
                    }

                    this->eye.ommatidia.push_back (omm);

                } catch (const std::exception& e) {
                    std::cerr << "Line " << line << " could not be read: " << e.what() << std::endl;
                }
            }
        }
    };

} // namespace oces
