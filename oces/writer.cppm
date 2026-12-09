// -*- C++ -*-
module;

#include <iostream>
#include <cstdint>
#include <string>
#include <fstream>
#include <chrono>
#include <filesystem>
#include <vector>

export module oces.writer;

export import oces.eye;
import sm.vec;
import sm.vvec;
import sm.base64;

export namespace oces
{
    union float_bytes
    {
        float f;
        std::uint8_t bytes[sizeof(float)];
    };

    struct writer
    {
        // Potentially a method of oces::eye? See how complex it gets...
        void write_gltf (const oces::eye& e, const std::string& filename)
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
                throw std::runtime_error ("oces::write_gltf(): Failed to open file for writing");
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

        //! Output the asset section of glTF
        void gltf_asset (std::ofstream& fout) const
        {
            fout << "  \"asset\" : {\n"
                 << "    \"generator\" : \"https://github.com/BrainBeatsBrawn/oces_viewer [version "
                 << oces::version_string() << "]: oces::writer::write_gltf()\",\n"
                 << "    \"version\" : \"2.0\"\n" // This version is the *glTF* version.
                 << "  },\n";
        }

        //! Output a minimal scenes section of glTF
        void gltf_scenes (std::ofstream& fout) const
        {
            fout << "  \"scenes\" : [ { \"nodes\" : [ 0 ] } ],\n";
        }

        //! Output a nodes section of glTF
        void gltf_nodes (const oces::eye& e, std::ofstream& fout) const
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
        void gltf_materials (std::ofstream& fout) const
        {
            fout << "  \"materials\" : [ { \"doubleSided\" : true } ],\n";
        }

        //! Output a meshes section of glTF
        void gltf_meshes (const oces::eye& e, std::ofstream& fout) const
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

        void gltf_oces_extension (const oces::eye& e, std::ofstream& fout) const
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

        std::string base64_vvecvecs (const sm::vvec<sm::vec<float, 3>>& vofv) const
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
        std::size_t bytes_vvecvecs (const sm::vvec<sm::vec<float, 3>>& vofv) const { return (3 * sizeof(float) * vofv.size()); }

        std::string base64_vvecfloats (const sm::vvec<float>& voff) const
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
        std::size_t bytes_vvecfloats (const sm::vvec<float>& voff) const { return (sizeof(float) * voff.size()); }

        // Output the buffers, bufferviews and accessors sections of glTF
        void gltf_buffers (const oces::eye& e, std::ofstream& fout) const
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
    };
}
