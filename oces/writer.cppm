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

        // Generate the CSV in a format that the biologist would provide this information. If
        // output_units_str is set, then output not in the units of the oces::eye, but converted
        // into the given units.
        export void write (const oces::eye& e, const std::string& filename_base,
                           const oces::length_units _output_units = oces::length_units::unset)
        {
            if (e.have_ommatidia() == false) {
                // No ommatidia, no files to output.
                std::cerr << __func__ << ": No ommatidia in this eye, returning\n";
                return;
            }

            bool have_rhab = e.have_rhabdomes();
            float factor = 1.0f;

            // Outputs several files, one for ommatidia, one for rhabdome/photoreceptor, one for eye/metadata
            std::string omm_filename = filename_base + "_ommatidia.csv";
            std::string rhab_filename = filename_base + "_rhabdomes.csv";
            std::string eye_filename = filename_base + "_metadata.csv";
            std::string head_filename = filename_base + "_head.gltf"; // head mesh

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

                // Metadata
                fout_eye << "\nMetadatum,Value\n"
                         << "species," << (e.species.empty() ? "unknown" : e.species) << "\n"
                         << "name," << (e.name.empty() ? "unknown" : e.name) << "\n";

                // length units
                oces::length_units output_units = _output_units;
                if (output_units == oces::length_units::unset) {
                    std::cout << "output_units unset, length_units from eye e\n";
                    fout_eye << "length_units," << e.length_units_str() << "\n";
                    output_units = e.units;
                } else {
                    std::cout << "output_units are " << oces::length_units_to_str (output_units) << "...\n";
                    fout_eye << "length_units," << oces::length_units_to_str (output_units) << "\n";
                }

                // Figure out the multiplier to generate output units
                const float factor1 = oces::length_units_to_m_factor (e.units);
                const float factor2 = oces::m_to_length_units_factor (output_units);
                factor = factor1 * factor2;
                std::cout << "units conversion factor = " << factor << std::endl;

                // creation date
                if (e.creation_date_initialized() == false) {
                    const std::chrono::time_point<std::chrono::system_clock> tp_utc { std::chrono::system_clock::now() };
                    fout_eye << "creationDatetime," << tp_utc << "\n";
                } else {
                    fout_eye << "creationDatetime," << e.creation_date_time_utc << "\n";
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
                             << (e.ommatidia[omm_i].position * factor).str_comma_separated (',') << ","
                             << e.ommatidia[omm_i].orientation.str_comma_separated (',')
                             << "," << e.ommatidia[omm_i].acceptance_angle
                             << "," << std::abs(e.ommatidia[omm_i].focal_offset) * factor
                             << "," << e.ommatidia[omm_i].diameter * factor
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
                if (have_rhab) { std::cerr << " and " << rhab_filename; }
                std::cerr << ") for output" << std::endl;
            }
        }
    }

    union float_bytes
    {
        float f;
        std::uint8_t bytes[sizeof(float)];
    };

    union uint32_bytes
    {
        std::uint32_t u;
        std::uint8_t bytes[sizeof(std::uint32_t)];
    };

    //! Output the asset section of glTF
    void gltf_asset (std::ofstream& fout, const char* calling_fn)
    {
        fout << "  \"asset\" : {\n"
             << "    \"generator\" : \"https://github.com/BrainBeatsBrawn/oces_viewer [version "
             << oces::version_string() << "], module oces.writer, function " << calling_fn << "\",\n"
             << "    \"version\" : \"2.0\"\n" // This version is the *glTF* version.
             << "  },\n";
    }

    //! Output a very minimal scenes section of glTF which has just one node
    void gltf_scenes (std::ofstream& fout)
    {
        fout << "  \"scenes\" : [ { \"nodes\" : [ 0 ] } ],\n";
    }

    // OCES-specific scenes section generation with 2 or 3 nodes for head, eye and mirror eye.
    void gltf_scenes_standalone_nodes (const oces::eye& e, std::ofstream& fout)
    {
        // The head is a standalone node, the eye is standalone and the mirror eye is also standalone.
        fout << "  \"scenes\" : [ { \"nodes\" : [ 0, 1";
        if (!e.mirror_eye_mesh.empty()) { fout << ", 2"; }
        fout << " ] } ],\n";
    }

#define STANDALONE_NODES 1

    //! Output a nodes section of glTF
    void gltf_nodes (const oces::eye& e, std::ofstream& fout)
    {
        std::uint32_t mi = 0u;
        fout << "  \"nodes\" : [\n";
        fout << "    {\n";
        if (!e.head_mesh.empty()) {
            fout << "      \"mesh\":" << mi++ << ",\n"
                 << "      \"name\":\"head\",\n";
#if 0
            fout << "      \"translation\" : " << e.head_mesh.transform.translation().str_mat() << ",\n"
                 << "      \"rotation\" : [" << e.head_mesh.transform.rotation().str_gltf() << "],\n"
                 << "      \"scale\" : " << e.head_mesh.transform.scaling_vec().str_mat() << ",\n";
#else
            fout << "      \"matrix\" : " << e.head_mesh.transform.arr.str_mat() << ",\n";
#endif
        }
#ifndef STANDALONE_NODES
        fout << "      \"children\" : [ 1";
        if (!e.mirror_eye_mesh.empty()) { fout << ", 2"; }
        fout << " ],\n";
#endif // else no children line
        fout << "      \"extensions\":{\n"
             << "        \"OCES_eyes\":{\n"
             << "          \"head\":true\n"
             << "        }\n"
             << "      }\n"
             << "    },\n";

        fout << "    {\n";
        if (e.get_eye_side() == oces::eye_side::right) {
            fout << "      \"name\":\"right-eye\",\n";
        } else {
            fout << "      \"name\":\"left-eye\",\n";
        }
        if (!e.eye_mesh.empty()) {
            fout << "      \"mesh\":" << mi++ << ",\n";
#if 0
            fout << "      \"translation\" : " << e.eye_mesh.transform.translation().str_mat() << ",\n"
                 << "      \"rotation\" : [" << e.eye_mesh.transform.rotation().str_gltf() << "],\n"
                 << "      \"scale\" : " << e.eye_mesh.transform.scaling_vec().str_mat() << ",\n";
#else
            fout << "      \"matrix\" : " << e.eye_mesh.transform.arr.str_mat() << ",\n";
#endif
        }
        fout << "      \"extensions\":{\n"
             << "        \"OCES_eyes\":{\n"
             << "          \"eye\":0,\n"
             << "          \"mirrorPlanes\": [0]\n" // This refers to the zeroth mirror plane in the extensions section.
             << "        }\n"
             << "      }\n"
             << "    }";
        if (!e.mirror_eye_mesh.empty()) {
            fout << ",\n    {\n"
                 << "      \"mesh\":" << mi++ << ",\n";
            if (e.get_eye_side() == oces::eye_side::right) {
                fout << "      \"name\":\"mirror-eye (left)\",\n";
            } else {
                fout << "      \"name\":\"mirror-eye (right)\",\n";
            }
#if 0
            // Extracting separate transl, rotn, scale from mirror_eye_mesh.transform fails (reflection is lost?)
            fout << "      \"translation\" : " << e.mirror_eye_mesh.transform.translation().str_mat() << ",\n"
                 << "      \"rotation\" : [" << e.mirror_eye_mesh.transform.rotation().str_gltf() << "],\n"
                 << "      \"scale\" : " << e.mirror_eye_mesh.transform.scaling_vec().str_mat();
#else
            fout << "      \"matrix\" : " << e.mirror_eye_mesh.transform.arr.str_mat();
#endif
            fout << "\n    }";
        }
        fout << "\n  ],\n";
    }

    //! Output a minimal materials section of glTF
    void gltf_materials (std::ofstream& fout)
    {
        fout << "  \"materials\" : [ { \"doubleSided\" : true } ],\n";
    }

    //! Output a meshes section of glTF
    void gltf_meshes (const oces::eye& e, std::ofstream& fout)
    {
        std::uint32_t head_mesh_buffer_idx = 0;
        std::uint32_t eye_mesh_buffer_idx = 0;
        std::uint32_t mirror_eye_mesh_buffer_idx = 0;
        std::uint32_t idx = 0;

        // This logic works out the buffer positions
        idx += 5; // number of properties buffers. could be e.get_number_of_properties() or similar
        if (!e.head_mesh.empty()) {
            head_mesh_buffer_idx = idx;
            idx += 3; // At least 3 buffers per meshgroup
            if (!e.head_mesh.colours.empty()) {
                idx++; // Plus maybe colour
            }
        }
        if (!e.eye_mesh.empty()) {
            eye_mesh_buffer_idx = idx;
            idx += 3;
            if (!e.eye_mesh.colours.empty()) { idx++; }
        }
        if (!e.mirror_eye_mesh.empty()) {
            mirror_eye_mesh_buffer_idx = idx;
            idx += 3;
            if (!e.mirror_eye_mesh.colours.empty()) { idx++; }
        }

        // glTF meshes
        if (!e.head_mesh.empty() || !e.eye_mesh.empty() || !e.mirror_eye_mesh.empty()) {
            fout << "  \"meshes\" : [";
        }
        bool first = true;
        if (!e.head_mesh.empty()) {
            if (!first) { fout << ",\n"; } else { fout << "\n"; first = false; }
            fout << "    {\n"
                 << "      \"name\" : \"head-mesh\",\n"
                 << "      \"primitives\" : [\n"
                 << "        {\n"
                 << "          \"attributes\" : {\n"
                 << "            \"POSITION\" : " << head_mesh_buffer_idx + 1 << ",\n"
                 << "            \"NORMAL\" : " << head_mesh_buffer_idx + 2 << "\n"
                 << "          },\n"
                 << "          \"indices\" : " << head_mesh_buffer_idx << ",\n"
                 << "          \"material\" : 0\n"
                 << "        }\n"
                 << "      ]\n"
                 << "    }";
        }
        if (!e.eye_mesh.empty()) {
            if (!first) { fout << ",\n"; } else { fout << "\n"; first = false; }
            fout << "    {\n"
                 << "      \"name\" : \"eye-mesh\",\n"
                 << "      \"primitives\" : [\n"
                 << "        {\n"
                 << "          \"attributes\" : {\n"
                 << "            \"POSITION\" : " << eye_mesh_buffer_idx + 1 << ",\n"
                 << "            \"NORMAL\" : " << eye_mesh_buffer_idx + 2 << "\n"
                 << "          },\n"
                 << "          \"indices\" : " << eye_mesh_buffer_idx << ",\n"
                 << "          \"material\" : 0\n"
                 << "        }\n"
                 << "      ]\n"
                 << "    }";
        }
        if (!e.mirror_eye_mesh.empty()) {
            if (!first) { fout << ",\n"; } else { fout << "\n"; first = false; }
            fout << "    {\n"
                 << "      \"name\" : \"mirror-eye-mesh\",\n"
                 << "      \"primitives\" : [\n"
                 << "        {\n"
                 << "          \"attributes\" : {\n"
                 << "            \"POSITION\" : " << mirror_eye_mesh_buffer_idx + 1 << ",\n"
                 << "            \"NORMAL\" : " << mirror_eye_mesh_buffer_idx + 2 << "\n"
                 << "          },\n"
                 << "          \"indices\" : " << mirror_eye_mesh_buffer_idx << ",\n"
                 << "          \"material\" : 0\n"
                 << "        }\n"
                 << "      ]\n"
                 << "    }";
        }
        if (!e.head_mesh.empty() || !e.eye_mesh.empty() || !e.mirror_eye_mesh.empty()) {
            fout << "\n  ],\n";
        }
    }

    void gltf_oces_extension (const oces::eye& e, std::ofstream& fout)
    {
        fout << "  \"extensionsUsed\" : [ \"OCES_eyes\" ],\n"
             << "  \"extensions\" : {\n"
             << "    \"OCES_eyes\" : {\n"
             << "      \"generator\" : { \"program\" : \"oces::writer\", \"version\" : \"" << oces::version_string() << "\" },\n";

        if (e.creation_date_initialized() == false) {
            const std::chrono::time_point<std::chrono::system_clock> tp_utc { std::chrono::system_clock::now() };
            fout << "      \"creationDatetime\" : \"" << tp_utc << "\",\n";
        } else {
            fout << "      \"creationDatetime\" : \"" << e.creation_date_time_utc << "\",\n";
        }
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
             << "      \"name\" : \"" << e.name << "\",\n"
             << "      \"species\" : \"" << e.species << "\",\n"
             << "      \"length_units\" : \"" << e.length_units_str() << "\",\n"
             << "      \"eyes\" : [\n"
             << "      {\n"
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

    std::string base64_vvecuints (const sm::vvec<std::uint32_t>& vofu)
    {
        std::vector<std::uint8_t> _bytes ((vofu.size() * 4), 0); // 4 bytes per uint32_t
        std::size_t b = 0u;
        uint32_bytes ub;
        for (auto i : vofu) {
            ub.u = i;
            _bytes[b++] = ub.bytes[0];
            _bytes[b++] = ub.bytes[1];
            _bytes[b++] = ub.bytes[2];
            _bytes[b++] = ub.bytes[3];
        }
        return sm::base64::encode (_bytes);
    }
    std::size_t bytes_vvecuints (const sm::vvec<std::uint32_t>& vofu) { return (sizeof(std::uint32_t) * vofu.size()); }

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

        std::uint32_t index = 0;
        fout << "    { "
             << "\"bufferView\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial lens positions\",\n"
             << "      \"componentType\" : 5126, "
             << "\"type\" : \"VEC3\", "
             << "\"count\" : " << omm_positions.size();
        // vertex position requires max/min to be specified in the gltf format. Not certain it's required for this buffer
        auto omm_positions_range = omm_positions.range();
        fout << ",\n      \"max\" : " << omm_positions_range.max.str_mat() << ", "
             << "\"min\" : " << omm_positions_range.min.str_mat()
             << " },\n";

        fout << "    { "
             << "\"bufferView\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial lens orientations\",\n"
             << "      \"componentType\" : 5126, "
             << "\"type\" : \"VEC3\", "
             << "\"count\" : " << omm_orientations.size();
        auto omm_orientations_range = omm_orientations.range();
        fout << ",\n      \"max\" : " << omm_orientations_range.max.str_mat() << ", "
             << "\"min\" : " << omm_orientations_range.min.str_mat()
             << " },\n";

        fout << "    { "
             << "\"bufferView\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial focal offsets\",\n"
             << "      \"componentType\" : 5126, "
             << "\"type\" : \"SCALAR\", "
             << "\"count\" : " << omm_focal_offsets.size()
             << " },\n";

        fout << "    { "
             << "\"bufferView\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial acceptance angles\",\n"
             << "      \"componentType\" : 5126, "
             << "\"type\" : \"SCALAR\", "
             << "\"count\" : " << omm_acceptance_angles.size()
             << " },\n";

        fout << "    { "
             << "\"bufferView\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial lens diameters\",\n"
             << "      \"componentType\" : 5126, "
             << "\"type\" : \"SCALAR\", "
             << "\"count\" : " << omm_diameters.size()
             << (e.head_mesh.empty() ? " }\n" : " },\n");

        // head mesh accessors
        if (!e.head_mesh.empty()) {
            // indices
            fout << "    { "
                 << "\"bufferView\" : " << index++ << ", \"$comment\" : \"head mesh indices\",\n      "
                 << "\"componentType\" : 5125, "
                 << "\"type\" : \"SCALAR\", "
                 << "\"count\" : " << e.head_mesh.indices.size()
                 << "},\n";
            // vpos
            fout << "    { "
                 << "\"bufferView\" : " << index++ << ", \"$comment\" : \"head mesh vertex posns\",\n      "
                 << "\"componentType\" : 5126, "
                 << "\"type\" : \"VEC3\", "
                 << "\"count\" : " << e.head_mesh.positions.size();
            // vertex position requires max/min to be specified in the gltf format
            auto positions_range = e.head_mesh.positions.range();
            fout << ",\n      \"max\" : " << positions_range.max.str_mat() << ", "
                 << "\"min\" : " << positions_range.min.str_mat()
                 << " },\n";
            // vnorm
            fout << "    { "
                 << "\"bufferView\" : " << index++ << ", \"$comment\" : \"head mesh vertex normals\",\n      "
                 << "\"componentType\" : 5126, "
                 << "\"type\" : \"VEC3\", "
                 << "\"count\" : " << e.head_mesh.normals.size();
            // vcol
            if (!e.head_mesh.colours.empty()) {
                fout << ",\n    { "
                     << "\"bufferView\" : " << index++ << ", \"$comment\" : \"head mesh vertex colours\",\n      "
                     << "\"componentType\" : 5126, "
                     << "\"type\" : \"VEC3\", "
                     << "\"count\" : " << e.head_mesh.colours.size()
                     << "}";
            } else {
                fout << "}";
            }
        }
        if (!e.eye_mesh.empty()) {
            // indices
            fout << ",\n    { "
                 << "\"bufferView\" : " << index++ << ", \"$comment\" : \"eye mesh indices\",\n      "
                 << "\"componentType\" : 5125, "
                 << "\"type\" : \"SCALAR\", "
                 << "\"count\" : " << e.eye_mesh.indices.size()
                 << "},\n";
            // vpos
            fout << "    { "
                 << "\"bufferView\" : " << index++ << ", \"$comment\" : \"eye mesh vertex posns\",\n      "
                 << "\"componentType\" : 5126, "
                 << "\"type\" : \"VEC3\", "
                 << "\"count\" : " << e.eye_mesh.positions.size();
            // vertex position requires max/min to be specified in the gltf format
            auto positions_range = e.eye_mesh.positions.range();
            fout << ",\n      \"max\" : " << positions_range.max.str_mat() << ", "
                 << "\"min\" : " << positions_range.min.str_mat()
                 << " },\n";
            // vnorm
            fout << "    { "
                 << "\"bufferView\" : " << index++ << ", \"$comment\" : \"eye mesh vertex normals\",\n      "
                 << "\"componentType\" : 5126, "
                 << "\"type\" : \"VEC3\", "
                 << "\"count\" : " << e.eye_mesh.normals.size();
            // vcol
            if (!e.eye_mesh.colours.empty()) {
                fout << ",\n    { "
                     << "\"bufferView\" : " << index++ << ", \"$comment\" : \"eye mesh vertex colours\",\n      "
                     << "\"componentType\" : 5126, "
                     << "\"type\" : \"VEC3\", "
                     << "\"count\" : " << e.eye_mesh.colours.size()
                     << "}";
            } else {
                fout << "}";
            }
        }
        if (!e.mirror_eye_mesh.empty()) {
            // indices
            fout << ",\n    { "
                 << "\"bufferView\" : " << index++ << ", \"$comment\" : \"mirror eye mesh indices\",\n      "
                 << "\"componentType\" : 5125, "
                 << "\"type\" : \"SCALAR\", "
                 << "\"count\" : " << e.mirror_eye_mesh.indices.size()
                 << "},\n";
            // vpos
            fout << "    { "
                 << "\"bufferView\" : " << index++ << ", \"$comment\" : \"mirror eye mesh vertex posns\",\n      "
                 << "\"componentType\" : 5126, "
                 << "\"type\" : \"VEC3\", "
                 << "\"count\" : " << e.mirror_eye_mesh.positions.size();
            // vertex position requires max/min to be specified in the gltf format
            auto positions_range = e.mirror_eye_mesh.positions.range();
            fout << ",\n      \"max\" : " << positions_range.max.str_mat() << ", "
                 << "\"min\" : " << positions_range.min.str_mat()
                 << " },\n";
            // vnorm
            fout << "    { "
                 << "\"bufferView\" : " << index++ << ", \"$comment\" : \"mirror eye mesh vertex normals\",\n      "
                 << "\"componentType\" : 5126, "
                 << "\"type\" : \"VEC3\", "
                 << "\"count\" : " << e.mirror_eye_mesh.normals.size();
            // vcol
            if (!e.mirror_eye_mesh.colours.empty()) {
                fout << ",\n    { "
                     << "\"bufferView\" : " << index++ << ", \"$comment\" : \"mirror eye mesh vertex colours\",\n      "
                     << "\"componentType\" : 5126, "
                     << "\"type\" : \"VEC3\", "
                     << "\"count\" : " << e.mirror_eye_mesh.colours.size()
                     << "}";
            } else {
                fout << "}";
            }
        }
        fout << "\n  ],\n";

        // glTF bufferViews
        index = 0;
        fout << "  \"bufferViews\" : [\n";

        fout << "    { "
             << "\"buffer\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial lens positions\",\n"
             << "      \"byteOffset\" : 0, "
             << "\"byteLength\" : " << bytes_vvecvecs (omm_positions) << ", "
             << "\"target\" : 34962 "
             << " },\n";

        fout << "    { "
             << "\"buffer\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial lens orientations\",\n"
             << "      \"byteOffset\" : 0, "
             << "\"byteLength\" : " << bytes_vvecvecs (omm_orientations) << ", "
             << "\"target\" : 34962 "
             << " },\n";

        fout << "    { "
             << "\"buffer\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial focal offsets\",\n"
             << "      \"byteOffset\" : 0, "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_focal_offsets) << ", "
             << "\"target\" : 34962 "
             << " },\n";

        fout << "    { "
             << "\"buffer\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial acceptance angles\",\n"
             << "      \"byteOffset\" : 0, "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_acceptance_angles) << ", "
             << "\"target\" : 34962 "
             << " },\n";

        fout << "    { "
             << "\"buffer\" : " << index++ << ", "
             << "\"$comment\" : \"ommatidial lens diameters\",\n"
             << "      \"byteOffset\" : 0, "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_diameters) << ", "
             << "\"target\" : 34962 "
             << (e.head_mesh.empty() ? " }\n" : " },\n");

        // head mesh buffer view
        if (!e.head_mesh.empty()) {
            // indices 5
            fout << "    { "
                 << "\"buffer\" : " << index++ << ", "
                 << "\"$comment\" : \"head mesh indices\",\n      "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecuints (e.head_mesh.indices) << ", "
                 << "\"target\" : 34963 "
                 << " },\n";
            // vpos 6
            fout << "    { "
                 << "\"buffer\" : " << index++ << ", "
                 << "\"$comment\" : \"head mesh vertex posns\",\n      "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.head_mesh.positions) << ", "
                 << "\"target\" : 34962 "
                 << " },\n";
            // vnorm 7
            fout << "    { "
                 << "\"buffer\" : " << index++ << ", "
                 << "\"$comment\" : \"head mesh vertex normals\",\n      "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.head_mesh.normals) << ", "
                 << "\"target\" : 34962 "
                 << " }";
            // vcol 8
            if (!e.head_mesh.colours.empty()) {
                fout << "\n    { "
                     << "\"buffer\" : " << index++ << ", "
                     << "\"$comment\" : \"head mesh vertex colours\",\n      "
                     << "\"byteOffset\" : 0, "
                     << "\"byteLength\" : " << bytes_vvecvecs (e.head_mesh.colours) << ", "
                     << "\"target\" : 34962 "
                     << " }";
            }
        }
        if (!e.eye_mesh.empty()) {
            // indices 9
            fout << ",\n    { "
                 << "\"buffer\" : " << index++ << ", "
                 << "\"$comment\" : \"eye mesh indices\",\n      "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecuints (e.eye_mesh.indices) << ", "
                 << "\"target\" : 34963 "
                 << " },\n";
            // vpos 10
            fout << "    { "
                 << "\"buffer\" : " << index++ << ", "
                 << "\"$comment\" : \"eye mesh vertex posns\",\n      "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.eye_mesh.positions) << ", "
                 << "\"target\" : 34962 "
                 << " },\n";
            // vnorm 11
            fout << "    { "
                 << "\"buffer\" : " << index++ << ", "
                 << "\"$comment\" : \"eye mesh vertex normals\",\n      "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.eye_mesh.normals) << ", "
                 << "\"target\" : 34962 "
                 << " }";
            // vcol 12
            if (!e.eye_mesh.colours.empty()) {
                fout << "\n    { "
                     << "\"buffer\" : " << index++ << ", "
                     << "\"$comment\" : \"eye mesh vertex colours\",\n      "
                     << "\"byteOffset\" : 0, "
                     << "\"byteLength\" : " << bytes_vvecvecs (e.eye_mesh.colours) << ", "
                     << "\"target\" : 34962 "
                     << " }";
            }
        }
        if (!e.mirror_eye_mesh.empty()) {
            // indices 13
            fout << ",\n    { "
                 << "\"buffer\" : " << index++ << ", "
                 << "\"$comment\" : \"mirror eye mesh indices\",\n      "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecuints (e.mirror_eye_mesh.indices) << ", "
                 << "\"target\" : 34963 "
                 << " },\n";
            // vpos 14
            fout << "    { "
                 << "\"buffer\" : " << index++ << ", "
                 << "\"$comment\" : \"mirror eye mesh vertex posns\",\n      "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.mirror_eye_mesh.positions) << ", "
                 << "\"target\" : 34962 "
                 << " },\n";
            // vnorm 15
            fout << "    { "
                 << "\"buffer\" : " << index++ << ", "
                 << "\"$comment\" : \"mirror eye mesh vertex normals\",\n      "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.mirror_eye_mesh.normals) << ", "
                 << "\"target\" : 34962 "
                 << " }";
            // vcol 16
            if (!e.mirror_eye_mesh.colours.empty()) {
                fout << "\n    { "
                     << "\"buffer\" : " << index++ << ", "
                     << "\"$comment\" : \"mirror eye mesh vertex colours\",\n      "
                     << "\"byteOffset\" : 0, "
                     << "\"byteLength\" : " << bytes_vvecvecs (e.mirror_eye_mesh.colours) << ", "
                     << "\"target\" : 34962 "
                     << " }";
            }
        }
        fout << "\n  ],\n";

        // glTF buffers
        fout << "  \"buffers\" : [\n";

        // ommatidial info buffers
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (omm_positions) << "\", "
             << "\"byteLength\" : " << bytes_vvecvecs (omm_positions) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (omm_orientations) << "\", "
             << "\"byteLength\" : " << bytes_vvecvecs (omm_orientations) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecfloats (omm_focal_offsets) << "\", "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_focal_offsets) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecfloats (omm_acceptance_angles) << "\", "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_acceptance_angles) << "},\n";
        fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecfloats (omm_diameters) << "\", "
             << "\"byteLength\" : " << bytes_vvecfloats (omm_diameters) << "}";

        // head mesh buffers
        if (!e.head_mesh.empty()) {
            // indices
            fout << ",\n    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecuints (e.head_mesh.indices) << "\", "
                 << "\"byteLength\" : " << bytes_vvecuints (e.head_mesh.indices) << "},\n";
            // pos
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (e.head_mesh.positions) << "\", "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.head_mesh.positions) << "},\n";
            // norm
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (e.head_mesh.normals) << "\", "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.head_mesh.normals) << "}";
            // col
            if (!e.head_mesh.colours.empty()) {
                fout << ",\n    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (e.head_mesh.colours) << "\", "
                     << "\"byteLength\" : " << bytes_vvecvecs (e.head_mesh.colours)<< "}";
            }
        }
        if (!e.eye_mesh.empty()) {
            // indices
            fout << ",\n    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecuints (e.eye_mesh.indices) << "\", "
                 << "\"byteLength\" : " << bytes_vvecuints (e.eye_mesh.indices) << "},\n";
            // pos
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (e.eye_mesh.positions) << "\", "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.eye_mesh.positions) << "},\n";
            // norm
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (e.eye_mesh.normals) << "\", "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.eye_mesh.normals) << "}";
            // col
            if (!e.eye_mesh.colours.empty()) {
                fout << ",\n    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (e.eye_mesh.colours) << "\", "
                     << "\"byteLength\" : " << bytes_vvecvecs (e.eye_mesh.colours)<< "}";
            }
        }
        if (!e.mirror_eye_mesh.empty()) {
            // indices
            fout << ",\n    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecuints (e.mirror_eye_mesh.indices) << "\", "
                 << "\"byteLength\" : " << bytes_vvecuints (e.mirror_eye_mesh.indices) << "},\n";
            // pos
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (e.mirror_eye_mesh.positions) << "\", "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.mirror_eye_mesh.positions) << "},\n";
            // norm
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (e.mirror_eye_mesh.normals) << "\", "
                 << "\"byteLength\" : " << bytes_vvecvecs (e.mirror_eye_mesh.normals) << "}";
            // col
            if (!e.mirror_eye_mesh.colours.empty()) {
                fout << ",\n    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (e.mirror_eye_mesh.colours) << "\", "
                     << "\"byteLength\" : " << bytes_vvecvecs (e.mirror_eye_mesh.colours)<< "}";
            }
        }

        fout << "\n  ]\n";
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

        gltf_asset (fout, __func__);
        #ifdef STANDALONE_NODES
        gltf_scenes_standalone_nodes (e, fout);
        #else
        gltf_scenes (fout);
        #endif
        gltf_nodes (e, fout);
        gltf_materials (fout);
        gltf_meshes (e, fout);
        gltf_oces_extension (e, fout);
        gltf_buffers (e, fout);

        fout << "}\n"; // JSON end
    }

    namespace gltf
    {
        // Write out a gltf file for a meshgroup
        export void write_meshgroup (const oces::meshgroup& mg, const std::string& filename)
        {
            std::ofstream fout;
            fout.open (filename, std::ios::out|std::ios::trunc);
            if (!fout.is_open()) {
                throw std::runtime_error ("oces::write_head(): Failed to open file for writing");
            }

            std::string nodename = mg.name; // meshgroup name may have -mesh on it. Strip this off
            std::string::size_type p = std::string::npos;
            if ((p = nodename.find ("-mesh")) != std::string::npos) { nodename.erase (p); }
            if (nodename.empty()) { nodename = "unknown"; }

            fout << "{\n"; // JSON start
            gltf_asset (fout, __func__);
            gltf_scenes (fout);

            fout << "  \"nodes\" : [\n";
            // Just one mesh
            fout << "    { \"mesh\" : " << 0
                 << ", \"name\" : \"" << nodename << "\""
                 << ", \"translation\" : " << mg.transform.translation().str_mat()
                 << ", \"rotation\" [: " << mg.transform.rotation().str_gltf() << "]"
                 << ", \"scale\" : " << mg.transform.scaling_vec().str_mat()
            // or: << ", \"matrix\" : " << mg.transform.arr.str_mat()
                 << " }\n";
            fout << "  ],\n";

            // Default material is single sided, so make it double sided
            fout << "  \"materials\" : [ { \"doubleSided\" : true } ],\n";

            fout << "  \"meshes\" : [\n";
            // Just one meshgroup
            fout << "    { ";
            if (!mg.name.empty()) {
                fout << "\"name\" : \"" << mg.name << "\", ";
            }
            fout << "\"primitives\" : [ { \"attributes\" : { \"POSITION\" : " << 1
                 << ", \"COLOR_0\" : " << 2
                 << ", \"NORMAL\" : " << 3 << " }, \"indices\" : " << 0 << ", \"material\": 0 } ] }"
                 << "\n";
            fout << "  ],\n";

            fout << "  \"accessors\" : [\n";

            // indices
            fout << "    { "
                 << "\"bufferView\" : " << 0 << ", "
            //<< "\"byteOffset\" : 0, "
            // 5123 unsigned short, 5121 unsigned byte, 5125 unsigned int, 5126 float:
                 << "\"componentType\" : 5125, "
                 << "\"type\" : \"SCALAR\", "
                 << "\"count\" : " << mg.indices.size()
                 << "},\n";
            // vpos
            fout << "    { "
                 << "\"bufferView\" : " << 1 << ", "
            //<< "\"byteOffset\" : 0, "
                 << "\"componentType\" : 5126, "
                 << "\"type\" : \"VEC3\", "
                 << "\"count\" : " << mg.positions.size();
            // vertex position requires max/min to be specified in the gltf format
            auto positions_range = mg.positions.range();
            fout << ", \"max\" : " << positions_range.max.str_mat() << ", "
                 << "\"min\" : " << positions_range.min.str_mat()
                 << " },\n";
            // vcol
            fout << "    { "
                 << "\"bufferView\" : " << 2 << ", "
            //<< "\"byteOffset\" : 0, "
                 << "\"componentType\" : 5126, "
                 << "\"type\" : \"VEC3\", "
                 << "\"count\" : " << mg.colours.size()
                 << "},\n";
            // vnorm
            fout << "    { "
                 << "\"bufferView\" : " << 3 << ", "
            //<< "\"byteOffset\" : 0, "
                 << "\"componentType\" : 5126, "
                 << "\"type\" : \"VEC3\", "
                 << "\"count\" : " << mg.normals.size()
                 << "}"
                 << "\n";

            fout << "  ],\n";

            fout << "  \"bufferViews\" : [\n";
            // indices
            fout << "    { "
                 << "\"buffer\" : " << 0 << ", "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecuints (mg.indices) << ", "
                 << "\"target\" : 34963 "
                 << " },\n";
            // vpos
            fout << "    { "
                 << "\"buffer\" : " << 1 << ", "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecvecs (mg.positions) << ", "
                 << "\"target\" : 34962 "
                 << " },\n";
            // vcol
            fout << "    { "
                 << "\"buffer\" : " << 2 << ", "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecvecs (mg.colours) << ", "
                 << "\"target\" : 34962 "
                 << " },\n";
            // vnorm
            fout << "    { "
                 << "\"buffer\" : " << 3 << ", "
                 << "\"byteOffset\" : 0, "
                 << "\"byteLength\" : " << bytes_vvecvecs (mg.normals) << ", "
                 << "\"target\" : 34962 "
                 << " }"
                 << "\n";

            fout << "  ],\n";

            fout << "  \"buffers\" : [\n";
            // indices
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecuints (mg.indices) << "\", "
                 << "\"byteLength\" : " << bytes_vvecuints (mg.indices) << "},\n";
            // pos
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (mg.positions) << "\", "
                 << "\"byteLength\" : " << bytes_vvecvecs (mg.positions) << "},\n";
            // col
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (mg.colours) << "\", "
                 << "\"byteLength\" : " << bytes_vvecvecs (mg.colours)<< "},\n";
            // norm
            fout << "    {\"uri\" : \"data:application/octet-stream;base64," << base64_vvecvecs (mg.normals) << "\", "
                 << "\"byteLength\" : " << bytes_vvecvecs (mg.normals) << "}\n";

            fout << "  ]\n"
                 << "}\n"; // JSON end
        }

        // Write out gltf file with just the head
        export void write_head (const oces::eye& e, const std::string& filename)
        {
            if (std::filesystem::is_regular_file (filename)) {
                std::cerr << filename << " exists already, not overwriting it\n";
                return;
            }

            oces::meshgroup mg = e.head_mesh;
            if (mg.colours.size() == 0) {
                mg.colours.resize (mg.positions.size(), sm::vec<float>{ 0.2f, 0.2f, 0.2f });
            }

            write_meshgroup (mg, filename);
        }

        // Write out gltf file with just the (main) eye manifold model
        export void write_eye_manifold (const oces::meshgroup& em, const std::string& filename)
        {
            if (std::filesystem::is_regular_file (filename)) {
                std::cerr << filename << " exists already, not overwriting it\n";
                return;
            }

            oces::meshgroup mg = em;
            if (mg.colours.size() == 0) {
                mg.colours.resize (mg.positions.size(), sm::vec<float>{ 0.5f, 0.5f, 0.5f });
            }

            write_meshgroup (mg, filename);
        }
    }
}
