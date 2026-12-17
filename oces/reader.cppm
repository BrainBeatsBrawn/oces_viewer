// -*- C++ -*-
module;

#include <iostream>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <string>
#include <sstream>
#include <filesystem>
#include <cmath>
#include <chrono>
#include <iomanip>
#include <ctime>
#include <string_view>
#include <format>

#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#if defined( WIN32 )
#pragma warning( push )
#pragma warning( disable : 4267 )
#endif
#include <tinygltf/tiny_gltf.h>
#if defined( WIN32 )
#pragma warning( pop )
#endif

export module oces.reader;

export import sm.mathconst;
export import sm.vvec;
export import sm.vec;
export import sm.mat;
export import sm.hexgrid;
import sm.hexgrid.hdf;
export import sm.bezcurvepath;
import sm.bezcurve;
import sm.centroid;
import sm.algo;
import sm.util;

export import oces.eye;
export import oces.hexeye;

export namespace oces
{
    /**
     * Read the time from dtstr in the format we use (RFC3339), with the option to be more relaxed
     * about the time format.
     */
    std::chrono::time_point<std::chrono::system_clock> read_rfc3339 (const std::string& dtstr, const bool be_relaxed = false)
    {
#ifdef __APPLE__
        // Apple with brew installed clang does not like parse, so use std::get_time, something like:
        std::istringstream in{dtstr};
        std::tm tm1 = {};
        in >> std::get_time (&tm1, "%Y-%m-%dT%H:%M:%SZ");
        if (in.fail()) {
            if (be_relaxed) { // Try a more relaxed parse
                std::istringstream in_rlx{dtstr};
                in_rlx >> std::get_time (&tm1, "%Y-%m-%d %H:%M:%S");
                if (in_rlx.fail()) { throw std::runtime_error ("Failed to read the time string"); }
            } else { throw std::runtime_error ("Failed to read the RFC3339 time string"); }
        }
        std::time_t tt = std::mktime (&tm1); // Converts std::tm to std::time_t
        const auto tp = std::chrono::system_clock::from_time_t (tt); // Convert time_t to chrono sys_time:
        return tp;
#else
        std::istringstream in{dtstr};
        std::chrono::sys_time<std::chrono::nanoseconds> tp;
        in >> std::chrono::parse ("%FT%TZ", tp);
        if (in.fail()) {
            if (be_relaxed) { // Try a more relaxed parse
                std::istringstream in_rlx{dtstr};
                in_rlx >> std::chrono::parse ("%F %T", tp);
                if (in_rlx.fail()) { throw std::runtime_error ("Failed to read the time string"); }
            } else { throw std::runtime_error ("Failed to read the RFC3339 time string"); }
        }
        return std::chrono::time_point_cast<std::chrono::system_clock::duration> (tp);
#endif
    }

    namespace gltf
    {
        /**
         * Copy data from the buffer identified by accessor_idx into the output vvec.
         *
         * \tparam T The type of the data elements in output. May be a scalar such as float or double, or a
         * fixed size data type such as sm::vec<float, 3> or float3
         *
         * \param model The initialized (by a tinygltf::TinyGLTF loader) tinygltf model reference.
         *
         * \param accessor_idx An integer index for the accessor to the glTF buffer
         *
         * \param output The output vvec. This will be resized, then filled with a *copy* of the data held
         * in the TinyGLTF model.
         */
        template<typename T>
        void get_buffer (const tinygltf::Model& model, const std::int32_t accessor_idx, std::vector<T>& output)
        {
            constexpr bool debug_get_buffer = false;

            if (accessor_idx == -1) { return; }

            const tinygltf::Accessor& gltf_accessor = model.accessors[accessor_idx];
            const tinygltf::BufferView& gltf_buffer_view = model.bufferViews[gltf_accessor.bufferView];
            const std::int32_t elmt_cmpt_byte_size = tinygltf::GetComponentSizeInBytes(gltf_accessor.componentType);
            const std::int32_t cmpts_in_type = tinygltf::GetNumComponentsInType(gltf_accessor.type);

            if (elmt_cmpt_byte_size == (static_cast<std::int32_t>(sizeof(T)) / cmpts_in_type)) {
                output.resize (gltf_accessor.count);
                // copy data from model.buffers[gltf_buffer_view.buffer].data (vector<unsigned char>) to vvec_of_vec.
                if constexpr (debug_get_buffer) {
                    std::cerr << "Memcpy " << gltf_accessor.count * elmt_cmpt_byte_size * cmpts_in_type
                              << " bytes from accessor index " << accessor_idx
                              << ", buffer view byte offset is " << gltf_buffer_view.byteOffset << "\n";
                }
                std::memcpy (output.data(),
                             model.buffers[gltf_buffer_view.buffer].data.data() + gltf_buffer_view.byteOffset,
                             gltf_accessor.count * elmt_cmpt_byte_size * cmpts_in_type);
            } else if (elmt_cmpt_byte_size < (static_cast<std::int32_t>(sizeof(T)) / cmpts_in_type)) {
                throw std::runtime_error (std::format ("Failed to memcpy in get_buffer because elmt_cmpt_byte_size = {} < sizeof(T) = {}\n"
                                                       " sizeof(T)/cmpts_in_type = {}",
                                                       elmt_cmpt_byte_size, static_cast<std::int32_t>(sizeof(T)),
                                                       (static_cast<std::int32_t>(sizeof(T)) / cmpts_in_type)));
            } else {
                throw std::runtime_error (std::format ("Failed to memcpy in get_buffer!\n cmpts_in_type = {}"
                                                       "\n elmt_cmpt_byte_size = {}\n sizeof(T) = {}\n sizeof(T)/cmpts_in_type = {}",
                                                       cmpts_in_type,
                                                       elmt_cmpt_byte_size,
                                                       static_cast<std::int32_t>(sizeof(T)),
                                                       (static_cast<std::int32_t>(sizeof(T)) / cmpts_in_type)));
            }
        }

        /**
         * Process nodes to read a mesh from the node named @meshnodename into the meshgroup @mg.
         *
         * Set @meshnodehit true if we got a hit for @meshnodename.
         *
         * This reads vertex positions, normals and indices, but not colours for now.
         *
         * If there exist OCES extensions in the node, AND the oces::eye pointer @p_eye is not null,
         * then it populates p_eye with the extension properties.
         */
        void process_node (oces::meshgroup& mg, const std::string& meshnodename, bool& meshnodehit,
                           const tinygltf::Model& model, const tinygltf::Node& gltf_node,
                           const sm::mat<float, 4>& parent_matrix, oces::eye* p_eye = nullptr)
        {
            constexpr bool debug_gltf = true;

            auto translation = sm::mat<float, 4>::identity();
            if (!gltf_node.translation.empty()) {
                auto tr = sm::vec<double>{ gltf_node.translation[0], gltf_node.translation[1], gltf_node.translation[2] };
                sm::vec<float> trf = tr.as<float>();
                translation.translate (trf);
            }
            auto rotation = sm::mat<float, 4>::identity();
            if (!gltf_node.rotation.empty()) {
                sm::quaternion<double> q(gltf_node.rotation[3], gltf_node.rotation[0], gltf_node.rotation[1], gltf_node.rotation[2]);
                rotation.rotate (q);
            }
            auto scale = sm::mat<float, 4>::identity();
            if (!gltf_node.scale.empty()) {
                scale.scale (sm::vec<double>({ gltf_node.scale[0], gltf_node.scale[1], gltf_node.scale[2] }).as<float>());
            }
            auto matrix = sm::mat<float, 4>::identity();
            if (!gltf_node.matrix.empty()) {
                for (std::uint32_t i = 0; i < 16; ++i) { matrix.arr[i] = static_cast<float>(gltf_node.matrix[i]); }
            }
            const sm::mat<float, 4> node_xform = parent_matrix * matrix * translation * rotation * scale;

            //
            // Read any extensions that exist
            //
            if (p_eye != nullptr)  {

                for (const auto& e : gltf_node.extensions) {

                    // e.first is string, e.second is a tinygltf Value
                    if (e.first != "OCES") { continue; } // We only have eyes for one extension
                    auto ev = e.second;
                    if (!ev.IsObject()) { continue; }

                    if constexpr (debug_gltf) { std::cout << "OCES node '" << gltf_node.name << "'\n"; }

                    if (ev.Has("eye") && ev.Get("eye").Get<bool>() == true) {

                        sm::vvec<int> dataAccessors;
                        // Load propertyData
                        auto propertyData = ev.Get ("propertyData");
                        dataAccessors.resize (propertyData.Size(), 0);
                        for (size_t i = 0; i < propertyData.Size(); ++i) {
                            auto pdprop = propertyData.Get(i);
                            if (pdprop.IsObject()) {
                                if (pdprop.Has("type")) {
                                    auto pdt = pdprop.Get("type");
                                    if (pdt.IsString() && pdt.Get<std::string>() == "ACCESSOR") {
                                        if (pdprop.Has("value")) {
                                            auto pdv = pdprop.Get("value");
                                            if (pdv.IsInt()) {
                                                // dataAccessors[i] is ACCESSOR with value pdv.Get<int>()
                                                dataAccessors[i] = pdv.Get<int>();
                                            }
                                        }
                                    } else if (pdt.IsString() && pdt.Get<std::string>() == "SINGLE") { // was COARSE
                                        throw std::runtime_error ("SINGLE pdprop value not yet implemented");
#if 0
                                        // Shouldn't be too hard:
                                        auto pdv = pdprop.Get("value");
                                        if (pdv.IsFloat()) {
                                            dataAccessors[i]_orsomething = pdv.Get<float>();
                                        }
#endif
                                    }
                                }
                            }
                        }

                        // Eye properties related to ACCESSORS or a scalar value
                        auto op = ev.Get("ommatidialProperties");
                        if (!op.IsObject()) {
                            if constexpr (debug_gltf) {
                                std::cerr << "Badly formed OCES glTF (OCES.ommatidialProperties is not a JSON object)\n";
                            }
                            continue;
                        }
                        if (!(op.Has("POSITION") && op.Has("ORIENTATION") && op.Has("FOCAL_OFFSET") && op.Has("DIAMETER"))) {
                            if constexpr (debug_gltf) {
                                std::cerr << "Badly formed OCES glTF (OCES.propertyData is not a JSON object)\n";
                            }
                            continue;
                        }
                        const int position_accessor = op.Get("POSITION").Get<int>();
                        const int orientation_accessor = op.Get("ORIENTATION").Get<int>();
                        const int focal_offset_accessor = op.Get("FOCAL_OFFSET").Get<int>();
                        const int diameter_accessor = op.Get("DIAMETER").Get<int>();

                        // Can now read the buffers into our member attributes position, orientation, etc
                        const int sz = static_cast<int>(dataAccessors.size()); // or propertyData.Size()
                        sm::vvec<sm::vec<float, 3>> _position;
                        sm::vvec<sm::vec<float, 3>> _orientation;
                        sm::vvec<float> _focal_offset;
                        sm::vvec<float> _diameter;
                        if (position_accessor < sz) { oces::gltf::get_buffer (model, dataAccessors[position_accessor], _position); }
                        if (orientation_accessor < sz) { oces::gltf::get_buffer (model, dataAccessors[orientation_accessor], _orientation); }
                        if (focal_offset_accessor < sz) { oces::gltf::get_buffer (model, dataAccessors[focal_offset_accessor], _focal_offset); }
                        if (diameter_accessor < sz) { oces::gltf::get_buffer (model, dataAccessors[diameter_accessor], _diameter); }
                        // Copy them into this->eye (FIXME: What if there are two eyes?)
                        if (_position.size() != _orientation.size()
                            || _position.size() != _focal_offset.size()
                            ||  _position.size() != _diameter.size()) {
                            throw std::runtime_error ("Malformed OCES file: POSITION, ORIENTATION, FOCAL_OFFSET and DIAMETER fields must have the same size.");
                        }
                        p_eye->ommatidia.resize (_position.size());
                        for (std::uint32_t i = 0; i < _position.size(); ++i) {
                            p_eye->ommatidia[i].id = i;
                            p_eye->ommatidia[i].position = _position[i];
                            p_eye->ommatidia[i].orientation = _orientation[i];
                            p_eye->ommatidia[i].focal_offset = _focal_offset[i];
                            p_eye->ommatidia[i].diameter = _diameter[i];
                            // Compound-ray eye files use acceptance angle, rather than optical lens diameter
                            p_eye->ommatidia[i].acceptance_angle = 2.0f * std::atan2 (_diameter[i] / 2.0f, std::abs (_focal_offset[i]));
                        }
                        if constexpr (debug_gltf) { std::cout << "-- Populated ommatidia\n"; }
                    } // if eye node

                    //
                    // If we're a OCES coordinate frame node
                    //
                    if (ev.Has ("frame") && ev.Get("frame").Get<bool>() == true) {
                        // Read name, species and other metadata data from "OCES"
                        if (ev.Has("name")) {
                            if (ev.Get("name").IsString()) {
                                p_eye->name = ev.Get("name").Get<std::string>();
                            } // else leave eye.name as its default value (unset)
                        }
                        if (ev.Has("species")) {
                            if (ev.Get("species").IsString()) {
                                p_eye->species = ev.Get("species").Get<std::string>();
                            }
                        }
                        if (ev.Has("length_units")) {
                            if (ev.Get("length_units").IsString()) {
                                p_eye->set_length_units (ev.Get("length_units").Get<std::string>());
                            }
                        }
                        if constexpr (debug_gltf) {
                            std::cout << "-- Frame node gives sample name: " << p_eye->name << ", species: " << p_eye->species
                                      << ", length units: " << p_eye->length_units_str() << std::endl;
                        }
                    } // if frame node

                    //
                    // If we're a mirror eye node
                    //
                    if (ev.Has ("mirrorEye") && ev.Get("mirrorEye").Get<bool>() == true) {
                        // Read mirror plane information from "OCES"
                        if (ev.Has("mirrorPlane")) {
                            auto mpv = ev.Get("mirrorPlane");
                            oces::plane mp;
                            std::string mp_normal_str = mpv.Get("normal").Get<std::string>();
                            if (mp_normal_str == "X"
                                || mp_normal_str == "FRONTAL"
                                || mp_normal_str == "LEFT"
                                || mp_normal_str == "RIGHT") {
                                mp.normal = sm::vec<float>::ux();
                            } else if (mp_normal_str == "Y"
                                       || mp_normal_str == "TRANSVERSE"
                                       || mp_normal_str == "DORSOVENTRAL"
                                       || mp_normal_str == "UP"
                                       || mp_normal_str == "DOWN") {
                                mp.normal = sm::vec<float>::uy();
                            } else if (mp_normal_str == "Z"
                                       || mp_normal_str == "SAGITTAL"
                                       || mp_normal_str == "ANTERIOR"
                                       || mp_normal_str == "POSTERIOR"
                                       || mp_normal_str == "ANTEPOSTERIOR"
                                       || mp_normal_str == "FORWARD"
                                       || mp_normal_str == "BACKWARD"
                                       || mp_normal_str == "FRONT"
                                       || mp_normal_str == "BACK") {
                                mp.normal = sm::vec<float>::uz();
                            } else {
                                // could also be an array of 3 numbers to specify a normal vector
                                if (mpv.Get("normal").IsArray()) {
                                    auto nrm = mpv.Get("normal");
                                    if (nrm.Size() == 3) {
                                        for (size_t j = 0; j < 3; ++j) {
                                            double element = nrm.Get(j).Get<double>();
                                            mp.normal[j] = static_cast<float>(element);
                                        }
                                    } else {
                                        throw std::runtime_error ("mirror plane normal specified with wrong number of dimensions");
                                    }
                                }
                            }

                            // may also need code to get the mirrorplane position
                            if (mpv.Get("position").IsArray()) {
                                auto posn = mpv.Get("position");
                                if (posn.Size() == 3) {
                                    for (size_t j = 0; j < 3; ++j) {
                                        double element = posn.Get(j).Get<double>();
                                        mp.origin[j] = static_cast<float>(element);
                                    }
                                } else {
                                    throw std::runtime_error ("mirror plane position specified with wrong number of dimensions");
                                }
                            }

                            p_eye->mirrorplanes.push_back (mp);
                            if constexpr (debug_gltf) {
                                std::cout << "-- mirror plane: " << mp.normal << "/" << mp.origin << " (normal/origin)" << std::endl;
                            }

                        }

                    } // if mirror eye node

                } // loop over extensions

            } // if p_eye is not nullptr

            if (gltf_node.mesh != -1) {
                const auto& gltf_mesh = model.meshes[gltf_node.mesh];
                if constexpr (debug_gltf == true) {
                    std::cerr << "-- mesh: '" << gltf_mesh.name << "'\n";
                }
                if (gltf_node.name == meshnodename) {
                    std::cerr << "-- have target node '"<< meshnodename << "' so read the mesh(es)\n";
                    meshnodehit = true;
                    for (auto& gltf_primitive : gltf_mesh.primitives) {
                        if (gltf_primitive.mode != TINYGLTF_MODE_TRIANGLES) { throw std::runtime_error ("Non-triangle primitive"); }
                        mg.name = gltf_mesh.name;
                        std::cerr << "-- mesh name: " << mg.name << std::endl;
                        // Indices
                        {
                            const tinygltf::Accessor& _accessor = model.accessors[gltf_primitive.indices];
                            const std::int32_t elmt_cmpt_byte_size = tinygltf::GetComponentSizeInBytes (_accessor.componentType);
                            const std::int32_t cmpts_in_type  = tinygltf::GetNumComponentsInType (_accessor.type);
                            if (cmpts_in_type != 1) { throw std::runtime_error ("Expect 1 component in type for indices"); }
                            if (elmt_cmpt_byte_size == 4) {
                                oces::gltf::get_buffer<std::uint32_t> (model, gltf_primitive.indices, mg.indices);
                            } else if (elmt_cmpt_byte_size == 2) {
                                std::vector<std::uint16_t> hmi16;
                                oces::gltf::get_buffer<std::uint16_t> (model, gltf_primitive.indices, hmi16);
                                // copy to meshgroup indices
                                mg.indices.resize (hmi16.size());
                                for (std::uint32_t i = 0; i < hmi16.size(); ++i) { mg.indices[i] = hmi16[i]; }
                            } else {
                                throw std::runtime_error ("Deal with 1 byte or 8 byte index size");
                            }
                        }
                        mg.transform = node_xform;
                        if constexpr (debug_gltf == true) { std::cerr << "-- Num triangles is indices size/3: " << mg.indices.size() / 3 << std::endl; }
                        // Positions
                        assert (gltf_primitive.attributes.find( "POSITION" ) !=  gltf_primitive.attributes.end());
                        const std::int32_t pos_accessor_idx = gltf_primitive.attributes.at ("POSITION");
                        oces::gltf::get_buffer<sm::vec<float>> (model, pos_accessor_idx, mg.positions);
                        if constexpr (debug_gltf == true) { std::cerr << "-- Num vertices(positions count): " << mg.positions.size() << std::endl; }

                        const auto& pos_gltf_accessor = model.accessors[pos_accessor_idx];
                        sm::vec<double> minvals = { pos_gltf_accessor.minValues[0], pos_gltf_accessor.minValues[1], pos_gltf_accessor.minValues[2] };
                        sm::vec<double> maxvals = { pos_gltf_accessor.maxValues[0], pos_gltf_accessor.maxValues[1], pos_gltf_accessor.maxValues[2] };
                        mg.object_aabb = sm::interval<sm::vec<float>> (minvals.as<float>(), maxvals.as<float>());
                        mg.world_aabb = sm::interval<sm::vec<float>> ((node_xform * mg.object_aabb.min).less_one_dim(),
                                                                      (node_xform * mg.object_aabb.max).less_one_dim());
                        // Normals
                        auto normal_accessor_iter = gltf_primitive.attributes.find ("NORMAL");
                        if (normal_accessor_iter != gltf_primitive.attributes.end()) {
                            if constexpr (debug_gltf == true) { std::cerr << "-- Has vertex normals: true\n"; }
                            const std::int32_t normal_accessor_idx = gltf_primitive.attributes.at ("NORMAL");
                            oces::gltf::get_buffer<sm::vec<float>> (model, normal_accessor_idx, mg.normals);
                        }
                        // omit to read texture coordinates
                        // omit handling of vertex colours
                    }
                }
            }

            if (!gltf_node.children.empty()) {
                for (std::int32_t child : gltf_node.children) {
                    oces::gltf::process_node (mg, meshnodename, meshnodehit, model, model.nodes[child], node_xform, p_eye);
                }
            }
        }

        // Read a mesh from the node named @meshnodename in gltf file @filename, returning a oces::meshgroup
        oces::meshgroup read_mesh (const std::string& filename, const std::string& meshnodename)
        {
            oces::meshgroup mg;

            tinygltf::Model model;
            tinygltf::TinyGLTF loader;
            std::string err = "";
            std::string warn = "";

            bool r_loader = loader.LoadASCIIFromFile (&model, &err, &warn, filename);
            if (!warn.empty()) { std::cerr << "glTF WARNING: " << warn << std::endl; }
            if (r_loader == false) {
                std::cerr << "Failed to load GLTF file '" << filename << "' with error '" << err << "'" << std::endl;
                return mg;
            }

            // Process nodes (to get the requested mesh)
            auto root_transform = sm::mat<float, 4>::identity();
            std::vector<int32_t> root_nodes (model.nodes.size(), 1);
            for (auto& gltf_node : model.nodes) {
                for (int32_t child : gltf_node.children) { root_nodes[child] = 0; }
            }

            bool hit = false;
            for (size_t i = 0; i < root_nodes.size(); ++i) {
                if (!root_nodes[i]) { continue; }
                auto& gltf_node = model.nodes[i];
                gltf::process_node (mg, meshnodename, hit, model, gltf_node, root_transform);
                if (hit) { break; }
            }

            return mg;
        }
    }

    /*
     * Base class for glTF and CSV readers
     */
    struct reader_base
    {
        std::string filename;
        std::string base_dir = "";

        // Original eye as read from the glTF OCES file
        oces::eye eye;

        // (Optional) Hex-equivalent eye and its associated hexgrid
        oces::hexeye<float> heye;

        // Set true if this->eye has been replaced with the hex equivalent eye (via setup_hexeye())
        bool eye_is_hex = false;

        // set true to ignore any mirrors while reading
        bool ignore_mirrors = false;

        // Set true after the file has been read
        bool read_success = false;

        virtual ~reader_base() {}

        void read (const std::string& _filename, const bool quiet = false)
        {
            this->filename = _filename;
            this->read_impl (quiet);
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

    protected:
        // Stats etc to be computed after reading
        void postprocess() { this->eye.postprocess(); }

        virtual void read_impl (const bool quiet) = 0;
    };

    /*
     * Reader class to read OCES glTF files
     */
    struct reader : public oces::reader_base
    {
        reader(){}
        reader (const std::string& _filename, const bool& _ignore_mirrors = false, const bool& _quiet = false)
        {
            this->ignore_mirrors = _ignore_mirrors;
            this->read (_filename, _quiet);
        }

    private:
        void read_impl (const bool quiet = false)
        {
            if (quiet == false) {
                std::cout << "\nReading glTF file " << filename << "\n------\n";
            }

            tinygltf::Model model;
            tinygltf::TinyGLTF loader;
            std::string err = "";
            std::string warn = "";

            bool r_loader = loader.LoadASCIIFromFile (&model, &err, &warn, this->filename);
            if (!warn.empty() && quiet == false) { std::cerr << "glTF WARNING: " << warn << std::endl; }
            if (r_loader == false) {
                if (quiet == false) {
                    std::cerr << "Failed to load GLTF file '" << filename << "' with error '" << err << "'" << std::endl;
                }
                return;
            }

            // We want to access extensions for the OCES stuff
            loader.SetStoreOriginalJSONForExtrasAndExtensions (true);

            // Calculate and store the path to the directory containing the file for relative includes
            this->base_dir = "";
            std::size_t slashPos = filename.find_last_of ("/\\") + 1; // (+1 to include the slash)
            if (slashPos != std::string::npos) { this->base_dir = filename.substr (0, slashPos); }

            bool oces_eyes_used = false;
            for (const auto& eu : model.extensionsUsed) {
                if (eu == "OCES") { oces_eyes_used = true; }
            }
            if (!oces_eyes_used && quiet == false) {
                std::cerr << "Warning: Did not find \"OCES\" in \"extensions\" section of glTF. Carrying on anyway...\n";
            }

            // model.extensions is a map<string, Value>
            for (const auto& e : model.extensions) {

                // e.first is string, e.second is a tinygltf Value
                if (e.first != "OCES") { continue; } // We only have eyes for one extension
                auto ev = e.second;

                if (!ev.IsObject()) { continue; }

                // Read the creation date from "OCES"
                if (ev.Has("creationDatetime")) {
                    try {
                        std::string dtstr = ev.Get("creationDatetime").Get<std::string>();
                        this->eye.creation_date_time_utc = oces::read_rfc3339 (dtstr);
                    } catch (const std::exception& _e) {}
                }
            }

            // Process nodes (to read the OCES properties and to get the head mesh)
            auto root_transform = sm::mat<float, 4>::identity();
            bool hit = false;
            std::vector<int32_t> root_nodes (model.nodes.size(), 1);
            for (auto& gltf_node : model.nodes) {
                for (int32_t child : gltf_node.children) { root_nodes[child] = 0; }
            }

            oces::meshgroup mg;
            for (size_t i = 0; i < root_nodes.size(); ++i) {
                if (!root_nodes[i]) { continue; }
                auto& gltf_node = model.nodes[i];
                oces::gltf::process_node (mg, "head", hit, model, gltf_node, root_transform, &this->eye);
                if (hit) {
                    this->eye.head_mesh = mg;
                    hit = false;
                }
            }

            // FOV
            // Find mean direction
            sm::vec<float> mean_dir = {};
            for (auto ori : this->eye.ommatidia) {
                sm::vec<float> orient = ori.orientation;
                orient.renormalize();
                mean_dir += orient;
            }
            mean_dir /= this->eye.ommatidia.size();
            sm::vvec<float> ang_from_mean;
            for (auto ori : this->eye.ommatidia) {
                auto a = ori.orientation.angle (mean_dir);
                ang_from_mean.push_back (a);
            }
            if (quiet == false) {
                std::cerr << "ang_from_mean max " << ang_from_mean.max() * sm::mathconst<float>::rad2deg << std::endl;
            }

            // Act on mirror planes and add to position arrays
            if (!this->eye.mirrorplanes.empty() && !this->ignore_mirrors) {
                this->eye.construct_mirror_eye();
            }

            if (quiet == false) { std::cout << "------\nSuccessfully parsed the glTF\n\n"; }
            this->read_success = true;
        }
    };

    namespace csv
    {
        /*
         * Reader for structured CSV files defining a OCES eye
         */
        struct reader : public oces::reader_base
        {
            // The filename base created from filename
            std::string filename_base;

            // Specific CSV filenames. Created from filename_base plus an appropriate suffix
            std::string filename_metadata;
            std::string filename_ommatidia;
            std::string filename_rhabdomes;
            // The head may be provided in a plain gltf file. Read it in along with the CSV files.
            std::string filename_headgltf;

            // File status for each of the filenames above
            std::filesystem::file_status filestatus_metadata;
            std::filesystem::file_status filestatus_ommatidia;
            std::filesystem::file_status filestatus_rhabdomes;
            std::filesystem::file_status filestatus_headgltf;

            // Header fields for processing ommatidium table
            std::vector<std::string> ommatidium_header;

            // For output. The gltf filename constructed from filename_base and ".gltf"
            std::string filename_oces;

            reader() {}
            reader (const std::string& _filename, const bool& _ignore_mirrors = false, const bool& _quiet = false)
            {
                this->ignore_mirrors = _ignore_mirrors;
                this->read (_filename, _quiet);
            }

        private:

            // We expect client code to pass one of myeye_eye.csv, myeye_ommatidia.csv or
            // myeye_rhabdomes.csv. From the one filename (this->filename) we reconstruct all three
            // filenames.
            void construct_filenames()
            {
                std::string_view s_metadata{"_metadata.csv"};
                std::string_view s_ommatidia{"_ommatidia.csv"};
                std::string_view s_rhabdomes{"_rhabdomes.csv"};

                this->filename_base = this->filename;
                if (this->filename.find (s_metadata) == this->filename.size() - s_metadata.size()) {
                    // filename is a metadata file
                    this->filename_metadata = this->filename;
                    this->filename_base.erase (this->filename.size() - s_metadata.size());
                    this->filename_ommatidia = std::format ("{}{}", this->filename_base, s_ommatidia);
                    this->filename_rhabdomes = std::format ("{}{}", this->filename_base, s_rhabdomes);

                } else if (this->filename.find ("_ommatidia.csv") == this->filename.size() - s_ommatidia.size()) {
                    // filename is an ommatidia file
                    this->filename_ommatidia = this->filename;
                    this->filename_base.erase (this->filename.size() - s_ommatidia.size());
                    this->filename_metadata = std::format ("{}{}", this->filename_base, s_metadata);
                    this->filename_rhabdomes = std::format ("{}{}", this->filename_base, s_rhabdomes);

                } else if (this->filename.find ("_rhabdomes.csv") == this->filename.size() - s_rhabdomes.size()) {
                    // filename is a rhabdomes (photoreceptor) file
                    this->filename_rhabdomes = this->filename;
                    this->filename_base.erase (this->filename.size() - s_rhabdomes.size());
                    this->filename_metadata = std::format ("{}{}", this->filename_base, s_metadata);
                    this->filename_ommatidia = std::format ("{}{}", this->filename_base, s_ommatidia);
                } else {
                    throw std::runtime_error (std::format("Expect *{}, *{} or *{} files ",
                                                          s_metadata, s_ommatidia, s_rhabdomes));
                }

                this->filename_oces = this->filename_base + ".gltf";
                this->filename_headgltf = this->filename_base + "_head.gltf";

                // Get the status of the files
                this->filestatus_metadata = std::filesystem::status (this->filename_metadata);
                this->filestatus_ommatidia = std::filesystem::status (this->filename_ommatidia);
                this->filestatus_rhabdomes = std::filesystem::status (this->filename_rhabdomes);
                this->filestatus_headgltf = std::filesystem::status (this->filename_headgltf);

                // Need at least these two
                if ((std::filesystem::is_regular_file (this->filestatus_metadata)
                     && std::filesystem::is_regular_file (this->filestatus_ommatidia)) == false) {
                    throw std::runtime_error ("Need both an _metadata.csv file and an _ommatidia.csv file.");
                }
            }

            void read_impl (const bool quiet = true)
            {
                if (quiet == false) {
                    std::cout << "\nReading CSV files " << filename << "\n------\n";
                }
                this->construct_filenames();
                if (quiet == false) { std::cout << "Reading _metadata.csv file\n"; }
                this->read_metadata();
                if (quiet == false) { std::cout << "Reading _ommatidia.csv file\n"; }
                this->read_ommatidia();
                if (std::filesystem::is_regular_file (this->filestatus_rhabdomes)) {
                    if (quiet == false) { std::cout << "Reading _rhabdomes.csv file\n"; }
                    this->read_rhabdomes_csv();
                }
                // Act on mirror planes and add to position arrays
                if (!this->eye.mirrorplanes.empty() && !this->ignore_mirrors) {
                    if (quiet == false) { std::cout << "Construct mirrored eye\n"; }
                    this->eye.construct_mirror_eye();
                }

                // Read the head gltf if it exists
                if (std::filesystem::is_regular_file (this->filestatus_headgltf)) {
                    // head_mesh is an oces::meshgroup
                    this->eye.head_mesh = oces::gltf::read_mesh (this->filename_headgltf, std::string("head"));
                }

                if (quiet == false) { std::cout << "------\nSuccessfully parsed the CSV\n\n"; }
                this->read_success = true;
            }

            // Which section of the _metadata.csv file are we in?
            enum class metadata_section : std::uint32_t
            {
                unknown,
                main,
                properties,
                mirror
            };

            // Read the whole-eye metadata table from a file like input_metadata.csv
            void read_metadata()
            {
                std::ifstream fin (this->filename_metadata.c_str(), std::ios::in);
                std::string line = {};
                auto section = metadata_section::unknown;
                if (fin.is_open()) {
                    while (getline (fin, line)) {
                        if (line.empty()) { continue; }

                        if (line.find ("Property") == 0) {
                            section = metadata_section::properties;
                            continue;
                        } else if (line.find ("Mirror_param") == 0) {
                            section = metadata_section::mirror;
                            continue;
                        } else if (line.find ("Metadatum") == 0) {
                            section = metadata_section::main;
                            continue;
                        }

                        if (section == metadata_section::properties) {
                            this->read_metadata_property_section_line (line);
                        } else if (section == metadata_section::mirror) {
                            this->read_metadata_mirror_section_line (line);
                        } else if (section == metadata_section::main) {
                            this->read_metadata_main_section_line (line);
                        } else {
                            continue;
                        }
                    }
                } else {
                    throw std::runtime_error ("Failed to read _metadata.csv file");
                }
            }

            // Read the ommatidia table from a file like input_ommatidia.csv
            void read_ommatidia()
            {
                std::ifstream fin (this->filename_ommatidia.c_str(), std::ios::in);
                std::string line = {};
                if (fin.is_open()) {
                    while (getline (fin, line)) {
                        this->read_ommatidia_line (line);
                    }
                } else {
                    throw std::runtime_error ("Failed to read ommatidia.csv file");
                }
            }

            // Read the rhabdome/photoreceptor table from a file like input_rhabdomes.csv
            void read_rhabdomes_csv()
            {
                std::cout << "(writeme) read " << this->filename_rhabdomes << std::endl;
            }

            // The "Metadatum" heading
            void read_metadata_main_section_line (const std::string& line)
            {
                std::cout << "Reading main metadata line " << line << std::endl;
                std::vector<std::string> tokens = sm::util::string_to_vector (line, ",");
                if (tokens.size() != 2) { // Note hardcoded format. 2 columns expected; Mdatadatum,Value
                    throw std::runtime_error (std::format ("read_metadata_main_section_line: Failed to read '{}' with: incorrect number of cols (expect 2)", line));
                }
                try {
                    if (tokens[0] == "species") {
                        this->eye.species = tokens[1];
                    } else if (tokens[0] == "name") {
                        this->eye.name = tokens[1];
                    } else if (tokens[0] == "length_units") {
                        this->eye.set_length_units (tokens[1]);
                    } else if (tokens[0] == "creationDatetime") {
                        try {
                            this->eye.creation_date_time_utc = oces::read_rfc3339 (tokens[1], true); // format in CSV not required to be RFC3339
                        } catch (const std::exception& _e) {
                            std::cerr << "Ignoring exception reading time: " << _e.what() << std::endl;
                        }
                    }
                } catch (const std::exception& e) {
                    std::cerr << "Line " << line << " could not be read: " << e.what() << std::endl;
                }
            }

            void read_metadata_property_section_line (const std::string& line)
            {
                // Tokenize line
                std::vector<std::string> tokens = sm::util::string_to_vector (line, ",");
                if (tokens.size() != 3) { // Note hardcoded format. 3 columns expected; Property,Type,Uncertainty
                    throw std::runtime_error (std::format ("read_metadata_property_section_line: Failed to read '{}' with: incorrect number of cols (expect 3)", line));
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

            void read_metadata_mirror_section_line (const std::string& line)
            {
                std::vector<std::string> tokens = sm::util::string_to_vector (line, ",");
                if (tokens.size() != 2) { // Note hardcoded format. 2 columns expected; Mirror_param,value
                    throw std::runtime_error (std::format ("read_metadata_mirror_section_line: Failed to read '{}' with: incorrect number of cols (expect 2)", line));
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
                if (tokens[0] == "length_units") {
                    oces::length_units u = oces::str_to_length_units (tokens[1]);
                    if (u != oces::length_units::unset) { this->eye.units = u; }
                    else { std::cerr << "Failed to convert " << tokens[1] << " into oces::length_units\n"; }
                }
            }

            void read_ommatidia_line (const std::string& line)
            {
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
    }
} // namespace oces
