// -*- C++ -*-
module;

#include <iostream>
#include <cstdint>
#include <string>
#include <fstream>
#include <cmath>

export module oces.csv_write;

export import oces.eye;

export namespace oces
{
    void write_compound_ray_csv (const oces::eye& e, const std::string& filename)
    {
        std::ofstream fout (filename.c_str(), std::ios::out | std::ios::trunc);
        if (fout.is_open()) {
            for (size_t i = 0; i < e.ommatidia.size(); ++i) {
                fout << e.ommatidia[i].position.str_comma_separated (' ') << " "
                     << e.ommatidia[i].orientation.str_comma_separated (' ')
                     << " " << e.ommatidia[i].acceptance_angle
                     << " " << std::abs(e.ommatidia[i].focal_offset)
                     << std::endl;
            }
            fout.close();
        }
    }

    // Generate the CSV in a format that the biologist would provide this information
    void write_csv_files (const oces::eye& e, const std::string& filename_base)
    {
        if (e.have_ommatidia() == false) {
            // No ommatidia, no files to output.
            std::cerr << __func__ << ": No ommatidia in this eye, returning\n";
            return;
        }

        bool have_rhab = e.have_rhabdomes();

        // Outputs several files, one for ommatidia, one for rhabdome/photoreceptor, one for eye/metadata
        std::string omm_filename = filename_base + "_ommatidia.csv";
        std::string rhab_filename = filename_base + "_rhabdomes.csv";
        std::string eye_filename = filename_base + "_eye.csv";
        // std::string head_filename = filename_base + "_head.csv"; // head, too?

        // The per-eye metadata CSV is in col format
        std::ofstream fout_eye (eye_filename.c_str(), std::ios::out | std::ios::trunc);
        if (fout_eye.is_open()) {

            fout_eye << "Property,Type,Uncertainty\n";

            fout_eye << "position," << oces::property_type_to_string (e.prop_types.position)
                     << "," << e.meas_uncertainty.position << '\n'
                     << "orientation," << oces::property_type_to_string (e.prop_types.orientation)
                     << "," << e.meas_uncertainty.orientation << '\n'
                     << "diameter," << oces::property_type_to_string (e.prop_types.diameter)
                     << "," << e.meas_uncertainty.diameter << '\n'
                     << "focal_offset," << oces::property_type_to_string (e.prop_types.focal_offset)
                     << "," << e.meas_uncertainty.focal_offset << '\n'
                     << "acceptance_angle," << oces::property_type_to_string (e.prop_types.acceptance_angle)
                     << "," << e.meas_uncertainty.acceptance_angle << '\n'
                     << "most_responsive_wavelength," << oces::property_type_to_string (e.prop_types.most_responsive_wavelength)
                     << "," << e.meas_uncertainty.most_responsive_wavelength << '\n';

            // Also mirror info
            if (!e.mirrorplanes.empty()) {
                fout_eye << "\nMirror_param,Value\n";
                std::uint32_t mi = 0u;
                for (auto mp : e.mirrorplanes) {
                    fout_eye << "mirrorplane_" << mi << "_origin," << mp.origin.str_comma_separated(' ') << "\n"
                             << "mirrorplane_" << mi++ << "_normal," << mp.normal.str_comma_separated(' ') << "\n";
                }
            }

            fout_eye.close();
        }

        std::ofstream fout_omm (omm_filename.c_str(), std::ios::out | std::ios::trunc);
        std::ofstream fout_rhab;
        if (have_rhab) {
            fout_rhab.open (rhab_filename.c_str(), std::ios::out | std::ios::trunc);
        }

        // We write out the non-mirrored eye, along with the mirror plane information
        std::uint32_t sz = e.ommatidia.size();
        if (!e.mirrors.empty()) { sz /= 2u; }

        if (fout_omm.is_open() && (!have_rhab || fout_rhab.is_open())) {
            fout_omm << "header_line,ommatidium_index,position_x,position_y,position_z,"
                     << "orientation_x,orientation_y,orientation_z,acceptance_angle,focal_offset,diameter\n";
            if (have_rhab) {
                fout_rhab << "header_line,rhabdome_index,ommatidium_index,most_responsive_wavelenth\n";
            }
            for (size_t omm_i = 0; omm_i < sz; ++omm_i) {
                fout_omm << "ommatidium_line," << e.ommatidia[omm_i].id << ","
                         << e.ommatidia[omm_i].position.str_comma_separated (',') << ","
                         << e.ommatidia[omm_i].orientation.str_comma_separated (',')
                         << "," << e.ommatidia[omm_i].acceptance_angle
                         << "," << std::abs(e.ommatidia[omm_i].focal_offset)
                         << "," << e.ommatidia[omm_i].diameter
                         << std::endl;
                if (have_rhab) {
                    for (size_t rhab_i = 0; rhab_i < e.ommatidia[omm_i].rhabdomes.size(); ++rhab_i) {
                        fout_rhab << "rhabdome_line," << e.ommatidia[omm_i].rhabdomes[rhab_i].id
                                  << "," << e.ommatidia[omm_i].id
                                  << "," << e.ommatidia[omm_i].rhabdomes[rhab_i].pr.most_responsive_wavelength
                                  << std::endl;
                    }
                }
            }
            fout_omm.close();
            if (have_rhab) { fout_rhab.close(); }
        } else {
            std::cerr << "Failed to open files (" << omm_filename;
            if (have_rhab) {
                std::cerr << " and " << rhab_filename;
            }
            std::cerr << ") for output" << std::endl;
        }
    }
}
