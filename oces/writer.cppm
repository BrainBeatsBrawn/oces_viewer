// -*- C++ -*-
module;

#include <iostream>
#include <cstdint>
#include <string>
#include <fstream>
#include <chrono>
#include <filesystem>
#include <vector>
#include <cmath>

export module oces.writer;

export import oces.eye;
import sm.vec;
import sm.vvec;
import sm.base64;

namespace oces
{
    namespace csv
    {
        export void write_compound_ray (const oces::eye& e, const std::string& filename)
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
        export void write (const oces::eye& e, const std::string& filename_base)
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
            std::string head_filename = filename_base + "_head.csv"; // head mesh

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
                                 << "mirrorplane_" << mi << "_normal," << mp.normal.str_comma_separated(' ') << "\n";
                        mi += 1;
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

    union float_bytes
    {
        float f;
        std::uint8_t bytes[sizeof(float)];
    };

    //! Output the asset section of glTF
    void gltf_asset (std::ofstream& fout)
    {
        fout << "  \"asset\" : {\n"
             << "    \"generator\" : \"https://github.com/BrainBeatsBrawn/oces_viewer [version "
             << oces::version_string() << "]: oces::writer::write_gltf()\",\n"
             << "    \"version\" : \"2.0\"\n" // This version is the *glTF* version.
             << "  },\n";
    }

    //! Output a minimal scenes section of glTF
    void gltf_scenes (std::ofstream& fout)
    {
        fout << "  \"scenes\" : [ { \"nodes\" : [ 0 ] } ],\n";
    }

    //! Output a nodes section of glTF
    void gltf_nodes (const oces::eye& e, std::ofstream& fout)
    {
        std::uint32_t mi = 0u;
        fout << "  \"nodes\" : [\n";
        if (!e.head_mesh.empty()) {
            fout << "    {\n"
                 << "      \"mesh\":" << mi++ << ",\n"
                 << "      \"name\":\"head\",\n"
                 << "      \"children\":[1],\n"
                 << "      \"extensions\":{\n"
                 << "        \"OCES_eyes\":{\n"
                 << "          \"head\":true\n"
                 << "        }\n"
                 << "      }\n"
                 << "    },\n";
        }
        fout << "    {\n";
        if (e.get_eye_side() == oces::eye_side::right) {
            fout << "      \"name\":\"right-eye\",\n";
        } else {
            fout << "      \"name\":\"left-eye\",\n";
        }
        fout << "      \"extensions\":{\n"
             << "        \"OCES_eyes\":{\n"
             << "          \"eye\":0,\n"
             << "          \"mirrorPlanes\": [0]\n" // This refers to the zeroth mirror plane in the extensions section.
             << "        }\n"
             << "      }\n"
             << "    }\n"
             << "  ],\n";
    }

    //! Output a minimal materials section of glTF
    void gltf_materials (std::ofstream& fout)
    {
        fout << "  \"materials\" : [ { \"doubleSided\" : true } ],\n";
    }

    //! Output a meshes section of glTF
    void gltf_meshes (const oces::eye& e, std::ofstream& fout)
    {
        // glTF meshes
        if (!e.head_mesh.empty()) {
            // FIXME: Add primitives to this...
            fout << "  \"meshes\" : [\n"
                 << "  {\n"
                 << "    \"name\" : \"head-mask-mesh\",\n"
                 << "    \"primitives\" : [\n"
                 << "    {\n"
                 << "      \"attributes\" : {\n"
                 << "        \"POSITION\" : 0,\n"
                 << "        \"NORMAL\" : 1,\n"
                 << "        \"TEXCOORD_0\" : 2\n"
                 << "      }\n"
                 << "      \"indices\" : 3\n" // 3 or whatever. Figure out
                 << "      \"material\" : 0\n"
                 << "    }\n"
                 << "    ]\n"
                 << "  }\n"
                 << "  ],\n";
        }
    }

    void gltf_oces_extension (const oces::eye& e, std::ofstream& fout)
    {
        const auto tp_utc { std::chrono::system_clock::now() };
        fout << "  \"extensionsUsed\" : [ \"OCES_eyes\" ],\n"
             << "  \"extensions\" : {\n"
             << "    \"OCES_eyes\" : {\n"
             << "      \"generator\" : { \"program\" : \"oces::writer\", \"version\" : \"" << oces::version_string() << "\" },\n"
             << "      \"creationDatetime\" : \"" << tp_utc << "\",\n";
#ifndef __APPLE__
        try {
            fout << "      \"creationDateLocaltime\" : \"" << std::chrono::get_tzdb().current_zone()->to_local(tp_utc) << "\",\n";
        } catch (const std::exception& e) {}
#endif
        fout << "      \"version\" : \"" << oces::version_string() << "\",\n"
             << "      \"mirrorPlanes\" : [\n";
        // for each e.mirrorPlanes...
        for (const oces::plane& mp : e.mirrorplanes) {
            std::string nstr = {};
            if (mp.normal == sm::vec<float, 3>::ux()) {
                nstr = "\"X\"";
            } else if (mp.normal == sm::vec<float, 3>::uy()) {
                nstr = "\"Y\"";
            } else if (mp.normal == sm::vec<float, 3>::uz()) {
                nstr = "\"Z\"";
            } else {
                nstr = mp.normal.str_mat(); // yields [ x, y, z ] which is glTF compatible
            }
            fout << "        { \"normal\" : " << nstr << " },\n"
                 << "        { \"position\" : " << mp.origin.str_mat() << " }\n";
        }
        fout << "      ],\n"
             << "      \"eyes\" : [\n"
             << "      {\n"
             << "        \"name\" : \"" << e.name << "\",\n"
             << "        \"species\" : \"" << e.species << "\",\n"
        // For now, any eye is of type POINT_OMMATIDIAL. I think we should lose SPHERICAL and
        // SURFACE_PROPERTIES as being unnecessary. That would be this 'type' field would go.
             << "        \"type\" : \"POINT_OMMATIDIAL\",\n"
             << "        \"ommatidialProperties\" : {\n" // Columns of the ommatidia table
             << "          \"POSITION\" : 0,\n"
             << "          \"ORIENTATION\" : 1,\n"
             << "          \"FOCAL_OFFSET\" : 2,\n"
             << "          \"DIAMETER\" : 3\n"
             << "        }\n"
        // We'd have photoreceptorProperties (or rhabdomeProperties) here.
             << "      }\n"
             << "      ],\n"
             << "      \"ommatidialProperties\" : [\n"
             << "        { \"type\" : \"ACCESSOR\", \"value\" : 0 },\n"
             << "        { \"type\" : \"ACCESSOR\", \"value\" : 1 },\n"
             << "        { \"type\" : \"ACCESSOR\", \"value\" : 2 },\n"
             << "        { \"type\" : \"ACCESSOR\", \"value\" : 4 }\n"
             << "      ]\n"
             << "    }\n" // OCES_eyes
             << "  },\n"; // extensions
    }

    std::string base64_vvecvecs (const sm::vvec<sm::vec<float, 3>>& vofv)
    {
        std::vector<std::uint8_t> _bytes ((vofv.size() * 12), 0); // 3 floats per vec, 4 bytes per float
        std::size_t b = 0u;
        float_bytes fb;
        for (auto v : vofv) {
            for (auto i : v) {
                fb.f = i;
                _bytes[b++] = fb.bytes[0];
                _bytes[b++] = fb.bytes[1];
                _bytes[b++] = fb.bytes[2];
                _bytes[b++] = fb.bytes[3];
            }
        }
        return sm::base64::encode (_bytes);
    }
    std::size_t bytes_vvecvecs (const sm::vvec<sm::vec<float, 3>>& vofv) { return (3 * sizeof(float) * vofv.size()); }

    std::string base64_vvecfloats (const sm::vvec<float>& voff)
    {
        std::vector<std::uint8_t> _bytes ((voff.size() * 4), 0); // 4 bytes per float
        std::size_t b = 0u;
        float_bytes fb;
        for (auto i : voff) {
            fb.f = i;
            _bytes[b++] = fb.bytes[0];
            _bytes[b++] = fb.bytes[1];
            _bytes[b++] = fb.bytes[2];
            _bytes[b++] = fb.bytes[3];
        }
        return sm::base64::encode (_bytes);
    }
    std::size_t bytes_vvecfloats (const sm::vvec<float>& voff) { return (sizeof(float) * voff.size()); }

    // Output the buffers, bufferviews and accessors sections of glTF
    void gltf_buffers (const oces::eye& e, std::ofstream& fout)
    {
        // Our buffers are:
        // A position column from the ommatidia table (motivates memory in this writer struct)

        std::uint32_t sz = e.ommatidia.size();
        if (!e.mirrorplanes.empty()) { sz /= 2; }

        // Rearrange the memory from the oces::eye
        sm::vvec<sm::vec<float, 3>> omm_positions (sz);
        sm::vvec<sm::vec<float, 3>> omm_orientations (sz);
        sm::vvec<float> omm_focal_offsets (sz);
        sm::vvec<float> omm_acceptance_angles (sz);
        sm::vvec<float> omm_diameters (sz);

        for (std::uint32_t i = 0; i < sz; ++i) {
            omm_positions[i] = e.ommatidia[i].position;
            omm_orientations[i] = e.ommatidia[i].orientation;
            omm_focal_offsets[i] = e.ommatidia[i].focal_offset;
            omm_acceptance_angles[i] = e.ommatidia[i].acceptance_angle;
            omm_diameters[i] = e.ommatidia[i].diameter;
        }

        // glTF accessors
        fout << "  \"accessors\" : [\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 0 << ", ";
        fout << "\"$comment\" : \"ommatidial lens positions\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"VEC3\", ";
        fout << "\"count\" : " << omm_positions.size();
        // vertex position requires max/min to be specified in the gltf format. Not certain it's required for this buffer
        auto omm_positions_range = omm_positions.range();
        fout << ",\n      \"max\" : " << omm_positions_range.max.str_mat() << ", ";
        fout << "\"min\" : " << omm_positions_range.min.str_mat();
        fout << " },\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 1 << ", ";
        fout << "\"$comment\" : \"ommatidial lens orientations\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"VEC3\", ";
        fout << "\"count\" : " << omm_orientations.size();
        auto omm_orientations_range = omm_orientations.range();
        fout << ",\n      \"max\" : " << omm_orientations_range.max.str_mat() << ", ";
        fout << "\"min\" : " << omm_orientations_range.min.str_mat();
        fout << " },\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 2 << ", ";
        fout << "\"$comment\" : \"ommatidial focal offsets\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"SCALAR\", ";
        fout << "\"count\" : " << omm_focal_offsets.size();
        fout << " },\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 3 << ", ";
        fout << "\"$comment\" : \"ommatidial acceptance angles\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"SCALAR\", ";
        fout << "\"count\" : " << omm_acceptance_angles.size();
        fout << " },\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 4 << ", ";
        fout << "\"$comment\" : \"ommatidial lens diameters\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"SCALAR\", ";
        fout << "\"count\" : " << omm_diameters.size();
        fout << " }\n";

        fout << "  ],\n";

        // glTF bufferViews
        fout << "  \"bufferViews\" : [\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 0 << ", ";
        fout << "\"$comment\" : \"ommatidial lens positions\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecvecs (omm_positions) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"positions\" ";
        fout << " },\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 1 << ", ";
        fout << "\"$comment\" : \"ommatidial lens orientations\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecvecs (omm_orientations) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"orientations\" ";
        fout << " },\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 2 << ", ";
        fout << "\"$comment\" : \"ommatidial focal offsets\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecfloats (omm_focal_offsets) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"focal_offsets\" ";
        fout << " },\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 3 << ", ";
        fout << "\"$comment\" : \"ommatidial acceptance angles\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecfloats (omm_acceptance_angles) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"acceptance_angles\" ";
        fout << " },\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 4 << ", ";
        fout << "\"$comment\" : \"ommatidial lens diameters\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecfloats (omm_diameters) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"diameters\" ";
        fout << " }\n";

        fout << "  ],\n";

        // glTF buffers
        fout << "  \"buffers\" : [\n";

        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (omm_positions) << "\", "
             << "\"byteLength\" : " << bytes_vvecvecs (omm_positions) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (omm_orientations) << "\", "
             << "\"byteLength\" : " << bytes_vvecvecs (omm_orientations) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecfloats (omm_focal_offsets) << "\", "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_focal_offsets) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecfloats (omm_acceptance_angles) << "\", "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_acceptance_angles) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecfloats (omm_diameters) << "\", "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_diameters) << "}\n";

        fout << "  ]\n";
    }

///////////////////////

    void gltf_meshgroup (const oces::meshgroup& mg, std::ofstream& fout)
    {
        fout << "  \"nodes\" : [\n";
        fout << "    {\n"
             << "      \"mesh\":0,\n"
             << "      \"name\":\"" << mg.name << "\",\n"
             << "      \"children\":[1]\n" // really?
             << "    },\n"
             << "  ],\n";

        // A minimal materials section of glTF
        fout << "  \"materials\" : [ { \"doubleSided\" : true } ],\n";

        // glTF meshes
        fout << "  \"meshes\" : [\n"
             << "  {\n"
             << "    \"name\" : \"head-mask-mesh\",\n"
             << "    \"primitives\" : [\n"
             << "    {\n"
             << "      \"attributes\" : {\n"
             << "        \"POSITION\" : 0,\n"
             << "        \"NORMAL\" : 1,\n"
             << "        \"TEXCOORD_0\" : 2\n"
             << "      }\n"
             << "      \"indices\" : 3\n" // 3 or whatever. Figure out
             << "      \"material\" : 0\n"
             << "    }\n"
             << "    ]\n"
             << "  }\n"
             << "  ],\n";

        // Output the buffers, bufferviews and accessors sections of glTF

        // Our buffers are:
        // Stuff from the meshgroup

        std::uint32_t sz = e.ommatidia.size();
        if (!e.mirrorplanes.empty()) { sz /= 2; }

        // Rearrange the memory from the oces::eye
        sm::vvec<sm::vec<float, 3>> omm_positions (sz);
        sm::vvec<sm::vec<float, 3>> omm_orientations (sz);
        sm::vvec<float> omm_focal_offsets (sz);
        sm::vvec<float> omm_acceptance_angles (sz);
        sm::vvec<float> omm_diameters (sz);

        for (std::uint32_t i = 0; i < sz; ++i) {
            omm_positions[i] = e.ommatidia[i].position;
            omm_orientations[i] = e.ommatidia[i].orientation;
            omm_focal_offsets[i] = e.ommatidia[i].focal_offset;
            omm_acceptance_angles[i] = e.ommatidia[i].acceptance_angle;
            omm_diameters[i] = e.ommatidia[i].diameter;
        }

        // glTF accessors
        fout << "  \"accessors\" : [\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 0 << ", ";
        fout << "\"$comment\" : \"ommatidial lens positions\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"VEC3\", ";
        fout << "\"count\" : " << omm_positions.size();
        // vertex position requires max/min to be specified in the gltf format. Not certain it's required for this buffer
        auto omm_positions_range = omm_positions.range();
        fout << ",\n      \"max\" : " << omm_positions_range.max.str_mat() << ", ";
        fout << "\"min\" : " << omm_positions_range.min.str_mat();
        fout << " },\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 1 << ", ";
        fout << "\"$comment\" : \"ommatidial lens orientations\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"VEC3\", ";
        fout << "\"count\" : " << omm_orientations.size();
        auto omm_orientations_range = omm_orientations.range();
        fout << ",\n      \"max\" : " << omm_orientations_range.max.str_mat() << ", ";
        fout << "\"min\" : " << omm_orientations_range.min.str_mat();
        fout << " },\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 2 << ", ";
        fout << "\"$comment\" : \"ommatidial focal offsets\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"SCALAR\", ";
        fout << "\"count\" : " << omm_focal_offsets.size();
        fout << " },\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 3 << ", ";
        fout << "\"$comment\" : \"ommatidial acceptance angles\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"SCALAR\", ";
        fout << "\"count\" : " << omm_acceptance_angles.size();
        fout << " },\n";

        fout << "    { ";
        fout << "\"bufferView\" : " << 4 << ", ";
        fout << "\"$comment\" : \"ommatidial lens diameters\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"componentType\" : 5126, ";
        fout << "\"type\" : \"SCALAR\", ";
        fout << "\"count\" : " << omm_diameters.size();
        fout << " }\n";

        fout << "  ],\n";

        // glTF bufferViews
        fout << "  \"bufferViews\" : [\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 0 << ", ";
        fout << "\"$comment\" : \"ommatidial lens positions\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecvecs (omm_positions) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"positions\" ";
        fout << " },\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 1 << ", ";
        fout << "\"$comment\" : \"ommatidial lens orientations\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecvecs (omm_orientations) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"orientations\" ";
        fout << " },\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 2 << ", ";
        fout << "\"$comment\" : \"ommatidial focal offsets\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecfloats (omm_focal_offsets) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"focal_offsets\" ";
        fout << " },\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 3 << ", ";
        fout << "\"$comment\" : \"ommatidial acceptance angles\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecfloats (omm_acceptance_angles) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"acceptance_angles\" ";
        fout << " },\n";

        fout << "    { ";
        fout << "\"buffer\" : " << 4 << ", ";
        fout << "\"$comment\" : \"ommatidial lens diameters\",\n";
        fout << "      \"byteOffset\" : 0, ";
        fout << "\"byteLength\" : " << bytes_vvecfloats (omm_diameters) << ", ";
        fout << "\"target\" : 34962, ";
        fout << "\"comment\" : \"diameters\" ";
        fout << " }\n";

        fout << "  ],\n";

        // glTF buffers
        fout << "  \"buffers\" : [\n";

        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (omm_positions) << "\", "
             << "\"byteLength\" : " << bytes_vvecvecs (omm_positions) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (omm_orientations) << "\", "
             << "\"byteLength\" : " << bytes_vvecvecs (omm_orientations) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecfloats (omm_focal_offsets) << "\", "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_focal_offsets) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecfloats (omm_acceptance_angles) << "\", "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_acceptance_angles) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecfloats (omm_diameters) << "\", "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_diameters) << "}\n";

        fout << "  ]\n";
    }

    // Write out gltf
    export void write (const oces::eye& e, const std::string& filename)
    {
        // Avoid overwriting:
        if (std::filesystem::is_regular_file (filename)) {
            std::cerr << filename << " exists already, not overwriting it\n";
            return;
        }

        std::cout << "Writing eye with " << e.ommatidia.size() << " ommatidia to " << filename << std::endl;

        std::ofstream fout;
        fout.open (filename, std::ios::out|std::ios::trunc);
        if (!fout.is_open()) {
            throw std::runtime_error ("oces::write(): Failed to open file for writing");
        }
        // Output the various sections of the gltf file
        fout << "{\n"; // JSON start

        gltf_asset (fout);
        gltf_scenes (fout);
        gltf_nodes (e, fout);
        gltf_materials (fout);
        gltf_meshes (e, fout);
        gltf_oces_extension (e, fout);
        gltf_buffers (e, fout);

        fout << "}\n"; // JSON end
    }

    // Write out gltf file with just the head
    export void write_head (const oces::eye& e, const std::string& filename)
    {
        // Avoid overwriting:
        if (std::filesystem::is_regular_file (filename)) {
            std::cerr << filename << " exists already, not overwriting it\n";
            return;
        }

        std::cout << "Writing head mesh to " << filename << std::endl;

        std::ofstream fout;
        fout.open (filename, std::ios::out|std::ios::trunc);
        if (!fout.is_open()) {
            throw std::runtime_error ("oces::write_head(): Failed to open file for writing");
        }
        // Output the various sections of the gltf file
        fout << "{\n"; // JSON start
        gltf_asset (fout);
        gltf_scenes (fout);
        gltf_meshgroup (e.head_mesh, fout); // nodes, materials, mesh and buffers
        fout << "}\n"; // JSON end
    }
}
