// -*- C++ -*-
module;

#include <iostream>
#include <cstdint>
#include <string>
#include <fstream>
#include <chrono>
#include <filesystem>

export module oces.writer;

export import oces.eye;

export namespace oces
{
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
#if 0
            gltf_buffers (e, fout);
#endif
            fout << "}\n"; // JSON end
        }

        //! Output the asset section of glTF
        void gltf_asset (std::ofstream& fout) const
        {
            fout << "  \"asset\" : {\n"
                 << "    \"generator\" : \"https://github.com/BrainBeatsBrawn/oces_viewer [version "
                 << oces::version_string() << "]: oces::writer::write_gltf()\",\n"
                 << "    \"version\" : \"2.0\"\n" // This version is the *glTF* version.
                 << "  }\n";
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
                 << "          \"eye\":0\n"
                 << "          \"mirrorPlanes\": [0]\n" // This refers to the zeroth mirror plane in the extensions section.
                 << "        }\n"
                 << "      }\n"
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
                 << "      \"creationDatetime\" : \"" << std::chrono::current_zone()->to_local(tp_utc) << "\",\n"
                 << "      \"version\" : \"" << oces::version_string() << "\",\n"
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
                fout << "        { \"normal\" : " << nstr << " }\n"
                     << "        { \"position\" : " << mp.origin.str_mat() << " }\n";
            }
            fout << "      ]\n"
                 << "      \"eyes\" : [\n"
                 << "      {\n"
                 << "        \"name\" : \"" << e.name << "\"\n"
                 << "        \"species\" : \"" << e.species << "\"\n"
            // For now, any eye is of type POINT_OMMATIDIAL. I think we should lose SPHERICAL and
            // SURFACE_PROPERTIES as being unnecessary. That would be this 'type' field would go.
                 << "        \"type\" : \"POINT_OMMATIDIAL\"\n"
                 << "        \"ommatidialProperties\" : {\n" // Columns of the ommatidia table
                 << "          \"POSITION\" : 0,\n"
                 << "          \"ORIENTATION\" : 1,\n"
                 << "          \"FOCAL_OFFSET\" : 2,\n"
                 << "          \"DIAMETER\" : 3,\n"
                 << "        }\n"
            // Possible we'd have photoreceptorProperties (or rhabdomeProperties) here.
                 << "      }\n"
                 << "      ],\n"
                 << "      \"ommatidialProperties\" : [\n"
                 << "      { \"type\" : \"ACCESSOR\", \"value\" : 4 }\n"
                 << "      { \"type\" : \"ACCESSOR\", \"value\" : 5 }\n"
                 << "      { \"type\" : \"ACCESSOR\", \"value\" : 6 }\n"
                 << "      { \"type\" : \"ACCESSOR\", \"value\" : 7 }\n"
                 << "      ]\n"
                 << "    }\n" // OCES_eyes
                 << "  }\n"; // extensions
        }

#if 0
        // Output the buffers, bufferviews and accessors sections of glTF
        void gltf_buffers (std::ofstream& fout) const
        {
            // Our buffers are:
            // A position column from the ommatidia table (motivates memory in this writer struct)

            // glTF buffers
            fout << "  \"buffers\" : [\n";
            for (std::size_t vmi = 0u; vmi < this->vm.size(); ++vmi) {
                // indices
                fout << "    {\"uri\" : \"data:application/octet-stream;base64," << this->vm[vmi]->indices_base64() << "\", "
                     << "\"byteLength\" : " << this->vm[vmi]->indices_bytes() << "},\n";
                // pos
                fout << "    {\"uri\" : \"data:application/octet-stream;base64," << this->vm[vmi]->vpos_base64() << "\", "
                     << "\"byteLength\" : " << this->vm[vmi]->vpos_bytes() << "},\n";
                // col
                fout << "    {\"uri\" : \"data:application/octet-stream;base64," << this->vm[vmi]->vcol_base64() << "\", "
                     << "\"byteLength\" : " << this->vm[vmi]->vcol_bytes() << "},\n";
                // norm
                fout << "    {\"uri\" : \"data:application/octet-stream;base64," << this->vm[vmi]->vnorm_base64() << "\", "
                     << "\"byteLength\" : " << this->vm[vmi]->vnorm_bytes() << "}";
                fout << (vmi < this->vm.size()-1 ? ",\n" : "\n");
            }
            fout << "  ],\n";

            // glTF bufferViews
            fout << "  \"bufferViews\" : [\n";
            for (std::size_t vmi = 0u; vmi < this->vm.size(); ++vmi) {
                // indices
                fout << "    { ";
                fout << "\"buffer\" : " << vmi*4 << ", ";
                fout << "\"byteOffset\" : 0, ";
                fout << "\"byteLength\" : " << this->vm[vmi]->indices_bytes() << ", ";
                fout << "\"target\" : 34963 ";
                fout << " },\n";
                // vpos
                fout << "    { ";
                fout << "\"buffer\" : " << 1+vmi*4 << ", ";
                fout << "\"byteOffset\" : 0, ";
                fout << "\"byteLength\" : " << this->vm[vmi]->vpos_bytes() << ", ";
                fout << "\"target\" : 34962 ";
                fout << " },\n";
                // vcol
                fout << "    { ";
                fout << "\"buffer\" : " << 2+vmi*4 << ", ";
                fout << "\"byteOffset\" : 0, ";
                fout << "\"byteLength\" : " << this->vm[vmi]->vcol_bytes() << ", ";
                fout << "\"target\" : 34962 ";
                fout << " },\n";
                // vnorm
                fout << "    { ";
                fout << "\"buffer\" : " << 3+vmi*4 << ", ";
                fout << "\"byteOffset\" : 0, ";
                fout << "\"byteLength\" : " << this->vm[vmi]->vnorm_bytes() << ", ";
                fout << "\"target\" : 34962 ";
                fout << " }";
                fout << (vmi < this->vm.size()-1 ? ",\n" : "\n");
            }
            fout << "  ],\n";

            // glTF accessors
            fout << "  \"accessors\" : [\n";
            for (std::size_t vmi = 0u; vmi < this->vm.size(); ++vmi) {
                this->vm[vmi]->computeVertexMaxMins();
                // indices
                fout << "    { ";
                fout << "\"bufferView\" : " << vmi*4 << ", ";
                fout << "\"byteOffset\" : 0, ";
                // 5123 unsigned short, 5121 unsigned byte, 5125 unsigned int, 5126 float:
                fout << "\"componentType\" : 5125, ";
                fout << "\"type\" : \"SCALAR\", ";
                fout << "\"count\" : " << this->vm[vmi]->indices_size();
                fout << "},\n";
                // vpos
                fout << "    { ";
                fout << "\"bufferView\" : " << 1+vmi*4 << ", ";
                fout << "\"byteOffset\" : 0, ";
                fout << "\"componentType\" : 5126, ";
                fout << "\"type\" : \"VEC3\", ";
                fout << "\"count\" : " << this->vm[vmi]->vpos_size()/3;
                // vertex position requires max/min to be specified in the gltf format
                fout << ", \"max\" : " << this->vm[vmi]->vpos_max() << ", ";
                fout << "\"min\" : " << this->vm[vmi]->vpos_min();
                fout << " },\n";
                // vcol
                fout << "    { ";
                fout << "\"bufferView\" : " << 2+vmi*4 << ", ";
                fout << "\"byteOffset\" : 0, ";
                fout << "\"componentType\" : 5126, ";
                fout << "\"type\" : \"VEC3\", ";
                fout << "\"count\" : " << this->vm[vmi]->vcol_size()/3;
                fout << "},\n";
                // vnorm
                fout << "    { ";
                fout << "\"bufferView\" : " << 3+vmi*4 << ", ";
                fout << "\"byteOffset\" : 0, ";
                fout << "\"componentType\" : 5126, ";
                fout << "\"type\" : \"VEC3\", ";
                fout << "\"count\" : " << this->vm[vmi]->vnorm_size()/3;
                fout << "}";
                fout << (vmi < this->vm.size()-1 ? ",\n" : "\n");
            }
            fout << "  ],\n";
        }

#endif
    };
}
