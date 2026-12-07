// -*- C++ -*-
module;

#include <iostream>
#include <cstdint>
#include <vector>
#include <string>
#include <fstream>

export module oces.eye;

import sm.mat;
import sm.util;
import sm.geometry;
import sm.centroid;
export import sm.vvec;
export import sm.vec;
export import sm.interval;

export namespace oces
{
    // A 2D plane in 3D, defined by an origin and a normal
    struct plane
    {
        sm::vec<float> origin = {};
        sm::vec<float> normal = sm::vec<float>::uz();
    };

    // For an *eye* plane, we define a 'forwards' vector in the plane, which is derived from the
    // uz() direction in the OCES frame of reference. This is therefore a coordinate frame.
    struct eyeplane
    {
        oces::plane p;
        // ez is p.normal
        sm::vec<float> ex = sm::vec<float>::ux();
        sm::vec<float> ey = sm::vec<float>::uy();
        // This transform takes a coordinate in the eye frame, and converts it to a coordinate in
        // the OCES model frame.
        sm::mat<float, 4> eye_to_oces = sm::mat<float, 4>::identity();
    };

    // This struct matches the layout of mplot::meshgroup
    struct meshgroup
    {
        std::string name;
        sm::mat<float, 4> transform = sm::mat<float, 4>::identity();
        sm::vvec<uint32_t> indices;
        sm::vvec<sm::vec<float>> positions;
        sm::vvec<sm::vec<float>> normals;
        sm::vvec<sm::vec<float>> colours;
        sm::interval<sm::vec<float>> object_aabb;
        sm::interval<sm::vec<float>> world_aabb;
        std::array<float, 3> single_colour = {0};
    };

    // Is the property measured, estimated, derived from measurements? This should be part of OCES.
    enum class property_type : std::uint32_t
    {
        unknown,
        measurement,
        estimate,
        derivation
    };

    std::string property_type_to_string (const property_type& ptype)
    {
        std::string rtn = "unknown";
        if (ptype == property_type::measurement) { rtn = "measurement"; }
        else if (ptype == property_type::estimate) { rtn = "estimate"; }
        else if (ptype == property_type::derivation) { rtn = "derivation"; }
        return rtn;
    }

    property_type string_to_property_type (const std::string& s)
    {
        property_type pt = property_type::unknown;
        if (s == "measurement") { pt = property_type::measurement; }
        else if (s == "estimate") { pt = property_type::estimate; }
        else if (s == "derivation") { pt = property_type::derivation; }
        return pt;
    }

    // Each set of properties may be measured, estimated or derived. The types of the data are
    // stored in this struct (on a per-eye basis, rather than a per-ommatidium/per-rhabdome basis)
    struct property_types
    {
        // Ommatidial properties
        property_type position = property_type::unknown;
        property_type orientation = property_type::unknown;
        property_type diameter = property_type::unknown;
        property_type focal_offset = property_type::unknown;
        property_type acceptance_angle = property_type::unknown;

        // Rhabdome/photoreceptor properties
        property_type most_responsive_wavelength = property_type::unknown;
    };

    // Estimates of uncertainty in property measurements (also property estimates and derivations)
    struct uncertainty
    {
        // Ommatidial properties

        // Position is 3D. This is an uncertainty radius
        float position = 0.0f;
        // Orientation is 3D. This is an uncertainty radius
        float orientation = 0.0f;
        float diameter = 0.0f;
        float focal_offset = 0.0f;
        float acceptance_angle = 0.0f;

        // Rhabdome/photoreceptor properties
        float most_responsive_wavelength = 0.0f;
    };

    // Properties that pertain to a photoreceptor
    struct photoreceptor
    {
        // Photoreceptor properties go here
        float most_responsive_wavelength = 0.0f; // Example of a possible property
        // float responsiveness_width = 0.0f;    // Width of a Gaussian model of the responsiveness curve
    };

    // Properties that pertain to a rhabdome, plus an associated photoreceptor
    struct rhabdome
    {
        // Each rhabdome has an ID. Related to the row in the input CSV from which the OCES file was created.
        std::uint32_t id = std::numeric_limits<std::uint32_t>::max();
        // For now, there's a 1:1 link between rhabdomes and photoreceptors
        photoreceptor pr;
    };

    // Properties of one ommatidium
    struct ommatidium
    {
        // Each ommatidium has an ID. Probably related to the row in the input CSV from which the OCES file was created.
        std::uint32_t id = std::numeric_limits<std::uint32_t>::max();

        sm::vec<float, 3> position = {};
        sm::vec<float, 3> orientation = {};
        float diameter = 0.0f;             // Units: m. Optical diameter.
        float focal_offset = 0.0f;         // Units: m
        float acceptance_angle = 0.0f;     // Units: radians. May be derived from diameter and focal offset or provided as initial measurement

        // An ommatidium contains some rhabdomes.
        std::vector<rhabdome> rhabdomes;
    };

    // This is a binary-compatible equivalent to struct cray::Ommatidium from cameras/CompoundEyeDataTypes.h in compound-ray.
    // Use reinterpret_cast<std::vector<oces::cray_ommatidium>*>(ommatidia) if your ommatidia originate inside compound ray.
    struct cray_ommatidium
    {
        sm::vec<float, 3> position = {};
        sm::vec<float, 3> direction = {};
        float acceptance_angle = 0.0f;
        float focal_offset = 0.0f;
    };

    // Which side of the animal is the eye from?
    enum class eye_side : std::uint8_t
    {
        unknown,
        left,
        right
    };

    // The OCES eye contains the actual data about the ommatidia in the eye (along with an optional
    // head mesh and mirrors). It contains all the information required to re-generate the gltf
    struct eye
    {
        // A compound eye consists of many ommatidia
        std::vector<ommatidium> ommatidia = {};

        // We should save measurement uncertainty in OCES
        uncertainty meas_uncertainty = {};

        // We allow for the type of the property measurements/estimates to be stored
        property_types prop_types = {};

        // position, projected onto the eye plane, and in the coordinate system defined by the eye
        // plane's normal (and what other vector? Probably a projection of uz, the forward axis in
        // the world.). Maybe just need transform * position.
        sm::vvec<sm::vec<float, 3>> eye_plane_coordinates = {};

        // The orientations, rotated into the eye plane
        sm::vvec<sm::vec<float, 3>> eye_plane_orientation = {}; // transform with this->eye_plane.eye_to_oces

        // Horizontal field of view (about the up axis, which is y in OCES)
        float horz_fov = 0.0f;
        // Vertical field of view (about the fwds axis, which is z in OCES)
        float vert_fov = 0.0f;

        // Horizontally projected orientations, for visualization
        sm::vvec<sm::vec<float, 3>> h_plane_orientation;
        sm::vvec<sm::vec<float, 3>> h_plane_position;
        // Vertically projected orientations, for visualization
        sm::vvec<sm::vec<float, 3>> v_plane_orientation;
        sm::vvec<sm::vec<float, 3>> v_plane_position;

        // Mean neighbour-neighbour distance of the closest 6 ommatidial neighbours
        float d_mean = 0.0f;

        // Most central ommatidium index
        std::uint32_t central_omm = std::numeric_limits<std::uint32_t>::max();
        // Neighbour indices
        sm::vec<sm::vec<float>, 6> central_neighbours = {};
        // The angles
        sm::vec<float, 6> central_neighbour_angles;

        // Maximum distance between any two ommatidia in the eye (just one, not a mirrored pair)
        float d_max = 0.0f;

        // A second eye may be mirrored by a mirrorplane
        std::vector<oces::plane> mirrorplanes;
        // Store the matrix for the mirrors defined in mirrorplanes
        std::vector<sm::mat<float, 4>> mirrors;

        // The first/main eye could have a plane whose normal is the average of the orientations and
        // origin is the mean location of the ommatidia. It also has an 'x' axis related to the 'z'
        // axis in the world frame. note that this plane has nothing to do with the OCES standard;
        // it's an addition by Seb to help replace the arbitrary, measured ommatidial positions with
        // an equivalent, perfectly hexagonal grid of ommatidia for simulation-friendly eyes.
        oces::eyeplane eye_plane;

        // If we have a head mesh, store it here
        oces::meshgroup head_mesh;

        // Ready to be used?
        bool ready = false;

        // Does this eye have any rhabdomes specified?
        bool have_rhabdomes() const
        {
            bool have_rhabdomes = false;

            // Ignore any mirror-generated eye (just means counting less)
            std::uint32_t sz = this->ommatidia.size();
            if (!this->mirrors.empty()) { sz /= 2u; }

            for (size_t omm_i = 0; omm_i < sz; ++omm_i) {
                if (this->ommatidia[omm_i].rhabdomes.size() > 0) {
                    have_rhabdomes = true;
                    break;
                }
            }
            return have_rhabdomes;
        }

        // Does this eye have any ommatidia specified?
        bool have_ommatidia() const { return this->ommatidia.size() > 0; }

        float diameter_mean() const
        {
            float dsum = 0.0f;
            for (auto omm : this->ommatidia) { dsum += omm.diameter; }
            dsum /= this->ommatidia.size();
            return dsum;
        }

        float diameter_std() const
        {
            sm::vvec<float> dia (this->ommatidia.size());
            for (std::uint32_t i = 0; i < this->ommatidia.size(); ++i) {
                dia[i] = this->ommatidia[i].diameter;
            }
            return dia.std();
        }

        sm::interval<float> diameter_range() const
        {
            auto rtn = sm::interval<float>::search_initialized();
            for (auto omm : this->ommatidia) { rtn.update (omm.diameter); }
            return rtn;
        }

        float acceptance_angle_mean() const
        {
            float dsum = 0.0f;
            for (auto omm : this->ommatidia) { dsum += omm.acceptance_angle; }
            dsum /= this->ommatidia.size();
            return dsum;
        }

        float acceptance_angle_std() const
        {
            sm::vvec<float> dia (this->ommatidia.size());
            for (std::uint32_t i = 0; i < this->ommatidia.size(); ++i) {
                dia[i] = this->ommatidia[i].acceptance_angle;
            }
            return dia.std();
        }

        sm::interval<float> acceptance_angle_range() const
        {
            auto rtn = sm::interval<float>::search_initialized();
            for (auto omm : this->ommatidia) { rtn.update (omm.acceptance_angle); }
            return rtn;
        }

        // An eye is 'right' if it 'looks in the negative x direction'. That is, if the mean value of
        // the x component of its orientation is < 0. (It is 'left' if this value is > 0).
        oces::eye_side get_eye_side() const
        {
            oces::eye_side side = oces::eye_side::unknown;
            if (!this->ready) { return side; }

            // If no mirror, work out sum(x) for all orientations; if there's a mirror, then sum(x) over the first half.
            std::uint32_t sz = this->ommatidia.size();
            if (!this->mirrors.empty()) { sz /= 2u; }

            float x = 0.0f;
            for (std::uint32_t i = 0u; i < sz; ++i) { x += this->ommatidia[i].orientation[0]; }

            if (x < 0.0f) {
                side = oces::eye_side::right;
            } else if (x > 0.0f) {
                side = oces::eye_side::left;
            }

            return side;
        }

        // Common function to find number of ommatidium in a single eye
        std::uint32_t get_omm_per_eye() const
        {
            std::uint32_t omm_per_eye = this->ommatidia.size();
            if (!this->mirrorplanes.empty()) {
                // Two eyes are stored in this->orientation.
                omm_per_eye /= 2u;
            }
            return omm_per_eye;
        }

        // In eye plane, find the most central OMM
        void compute_central()
        {
            const std::uint32_t omm_per_eye = this->get_omm_per_eye();

            auto ctrd = sm::algo::centroid (this->eye_plane_coordinates).less_one_dim();

            float min_d_c = std::numeric_limits<float>::max();
            for (std::uint32_t i = 0; i < omm_per_eye; ++i) {
                sm::vec<float, 2> pi = this->eye_plane_coordinates[i].less_one_dim();
                float d_c = (pi - ctrd).length();
                if (d_c < min_d_c) {
                    this->central_omm = i; // index of central ommatidium
                    min_d_c = d_c;
                }
            }

            if (central_omm > this->eye_plane_coordinates.size()) {
                // std::cerr << "Out of range of position?\n";
                return;
            }

            sm::vec<float, 6> nearest_6 = {};
            nearest_6.set_from (std::numeric_limits<float>::max());
            const auto& pi = this->eye_plane_coordinates[this->central_omm];
            for (std::uint32_t j = 0; j < omm_per_eye; ++j) {
                if (j == this->central_omm) { continue; }
                const auto& pj = this->eye_plane_coordinates[j];
                const float dij = (pi - pj).length();
                // If dij is less than any, replace the biggest
                auto kbig = nearest_6.argmax();
                for (std::uint32_t k = 0; k < 6; ++k) {
                    if (dij <= nearest_6[k]) {
                        nearest_6[kbig] = dij;
                        this->central_neighbours[kbig] = pj;
                        break;
                    }
                }
            }

            for (std::uint32_t k = 0; k < 6; ++k) {
                this->central_neighbour_angles[k] = pi.less_one_dim().angle (this->central_neighbours[k].less_one_dim());
            }
        }

        // Find a mean neighbour-to-neighbour distance. (EyeVisual does something like this, too,
        // but it finds the min distance for *each* ommatidium rather than an average.
        // While at it, find d_max - the maximum straight line distance between any pair of ommatidia
        void compute_neighbour_distance()
        {
            const std::uint32_t omm_per_eye = this->get_omm_per_eye();

            if (omm_per_eye < 7) {
                // we'd not fill nearest_6 with valid distances
                // std::cerr << "compute_neighbour_distance(): Too few ommatidia for this function; returning\n";
                return;
            }

            this->d_mean = 0.0f;
            this->d_max = 0.0f;
            for (std::uint32_t i = 0; i < omm_per_eye; ++i) {
                sm::vec<float, 6> nearest_6 = {};
                nearest_6.set_from (std::numeric_limits<float>::max());
                const auto& pi = this->ommatidia[i].position;
                for (std::uint32_t j = 0; j < omm_per_eye; ++j) {
                    if (j == i) { continue; }
                    const auto& pj = this->ommatidia[j].position;
                    const float dij = (pi - pj).length();
                    this->d_max = dij > this->d_max ? dij : this->d_max;
                    // If dij is less than any, replace the biggest
                    auto kbig = nearest_6.argmax();
                    for (std::uint32_t k = 0; k < 6; ++k) {
                        if (dij <= nearest_6[k]) {
                            nearest_6[kbig] = dij;
                            break;
                        }
                    }
                }
                this->d_mean += nearest_6.mean();
            }
            this->d_mean /= omm_per_eye;
        }

        // Project each ommatidium position onto the eye plane. This becomes a vector of 3D values
        // that have their first two coordinates in the plane, with the third coordinate being the
        // height above/below the plane.
        void compute_projections_on_eye_plane()
        {
            const std::uint32_t omm_per_eye = this->get_omm_per_eye();

            this->eye_plane_coordinates.resize (omm_per_eye, {});
            this->eye_plane_orientation.resize (omm_per_eye, {});

            auto tfm_position = this->eye_plane.eye_to_oces.inverse();
            auto tfm_orientation = tfm_position.linear();
            for (std::uint32_t i = 0; i < omm_per_eye; ++i) {
                this->eye_plane_coordinates[i] = (tfm_position * this->ommatidia[i].position).less_one_dim();
                this->eye_plane_orientation[i] = tfm_orientation * this->ommatidia[i].orientation;
            }
        }

        // Find the normal and origin of this->eye_plane
        void compute_eye_plane()
        {
            const std::uint32_t omm_per_eye = this->get_omm_per_eye();
            this->eye_plane.p.origin = {};
            this->eye_plane.p.normal = {};
            for (std::uint32_t i = 0; i < omm_per_eye; ++i) {
                this->eye_plane.p.origin += this->ommatidia[i].position;
                this->eye_plane.p.normal += this->ommatidia[i].orientation;
            }
            this->eye_plane.p.origin /= omm_per_eye;
            this->eye_plane.p.normal.renormalize();
            // The ommatidia are arranged with 'z' as the forward direction. So we cross the eye
            // plane normal with 'z' which gives us our 'up wrt to the eye' 'y' direction.
            this->eye_plane.ey = this->eye_plane.p.normal.cross (sm::vec<float>::uz());
            this->eye_plane.ey.renormalize();
            // Then, ey cross normal gives us an 'x' direction which is forwards. So when you hide
            // the head, and press 'z' to show the reprojection axes in oces_viewer, the red 'x'
            // axis is 'forwards for the animal'.
            this->eye_plane.ex = this->eye_plane.ey.cross (this->eye_plane.p.normal); // guaranteed unit vector

            this->eye_plane.eye_to_oces.frombasis_inplace (this->eye_plane.ex, this->eye_plane.ey, this->eye_plane.p.normal);
            // That covers the rotation between the bases, but we also need a translation:
            this->eye_plane.eye_to_oces.pretranslate (this->eye_plane.p.origin);
        }

        // Find the maximum fields of view both horizontal and vertical
        void compute_fov_max()
        {
            auto horz_fov_r = sm::interval<float>::search_initialized();
            auto vert_fov_r = sm::interval<float>::search_initialized();

            const std::uint32_t omm_per_eye = this->get_omm_per_eye();

            this->h_plane_orientation.resize (omm_per_eye);
            this->v_plane_orientation.resize (omm_per_eye);
            this->h_plane_position.resize (omm_per_eye);
            this->v_plane_position.resize (omm_per_eye);

            for (std::uint32_t i = 0; i < omm_per_eye; ++i) {
                // horz fov
                auto onto_y_i = sm::geometry::vector_plane_projection (sm::vec<>::uy(), this->ommatidia[i].orientation);
                this->h_plane_orientation[i] = onto_y_i;
                this->h_plane_position[i] = sm::geometry::vector_plane_projection (sm::vec<>::uy(), this->ommatidia[i].position);
                // vert fov
                auto onto_z_i = sm::geometry::vector_plane_projection (sm::vec<>::uz(), this->ommatidia[i].orientation);
                this->v_plane_orientation[i] = onto_z_i;
                this->v_plane_position[i] = sm::geometry::vector_plane_projection (sm::vec<>::uz(), this->ommatidia[i].position);

                // Compare angle to all others
                for (std::uint32_t j = 0; j < omm_per_eye; ++j) {
                    if (j != i) {
                        // project onto the plane
                        auto onto_y_j = sm::geometry::vector_plane_projection (sm::vec<>::uy(), this->ommatidia[j].orientation); // horz fov
                        auto onto_z_j = sm::geometry::vector_plane_projection (sm::vec<>::uz(), this->ommatidia[j].orientation); // vert fov

                        float horz_ang = onto_y_i.angle (onto_y_j);
                        float vert_ang = onto_z_i.angle (onto_z_j);
                        horz_fov_r.update (horz_ang);
                        vert_fov_r.update (vert_ang);
                    }
                }
            }

            this->horz_fov = horz_fov_r.max;
            this->vert_fov = vert_fov_r.max;
        }

        void postprocess()
        {
            this->compute_fov_max();
            this->compute_neighbour_distance();
            this->compute_eye_plane();
            this->compute_projections_on_eye_plane();
            this->compute_central();
            this->ready = true;
        }

        // Make the mirror eye by reflecting the positions, orientations (etc), appending new values onto this->position, etc.
        void construct_mirror_eye()
        {
            if (!this->mirrorplanes.empty()) {

                this->mirrors.clear();

                // Get size for one eye
                size_t sz = this->ommatidia.size();

                // Make space
                this->ommatidia.resize (2 * sz);

                sm::mat<float, 4> mirror = sm::mat<float, 4>::reflection (this->mirrorplanes[0].origin, this->mirrorplanes[0].normal);
                this->mirrors.push_back (mirror); // Saved for client code to use
                for (size_t i = 0; i < sz; ++i) {
                    // Mirror position and direction
                    sm::vec<float> mpos = (mirror * this->ommatidia[i].position).less_one_dim();
                    sm::vec<float> mdir = (mirror * this->ommatidia[i].orientation).less_one_dim();
                    this->ommatidia[sz + i].id = sz + i;
                    this->ommatidia[sz + i].position = mpos;
                    this->ommatidia[sz + i].orientation = mdir;
                    // Focal offset, diameter and acceptance angle are simply copied
                    this->ommatidia[sz + i].focal_offset = this->ommatidia[i].focal_offset;
                    this->ommatidia[sz + i].diameter = this->ommatidia[i].diameter;
                    this->ommatidia[sz + i].acceptance_angle = this->ommatidia[i].acceptance_angle;
                }
            }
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
                this->prop_types.position = oces::string_to_property_type (tokens[1]);
                this->meas_uncertainty.position = std::stof (tokens[2]);
            } else if (tokens[0] == "orientation") {
                this->prop_types.orientation = oces::string_to_property_type (tokens[1]);
                this->meas_uncertainty.orientation = std::stof (tokens[2]);
            } else if (tokens[0] == "diameter") {
                this->prop_types.diameter = oces::string_to_property_type (tokens[1]);
                this->meas_uncertainty.diameter = std::stof (tokens[2]);
            } else if (tokens[0] == "focal_offset") {
                this->prop_types.focal_offset = oces::string_to_property_type (tokens[1]);
                this->meas_uncertainty.focal_offset = std::stof (tokens[2]);
            } else if (tokens[0] == "acceptance_angle") {
                this->prop_types.acceptance_angle = oces::string_to_property_type (tokens[1]);
                this->meas_uncertainty.acceptance_angle = std::stof (tokens[2]);
            } else if (tokens[0] == "most_responsive_wavelength") {
                this->prop_types.most_responsive_wavelength = oces::string_to_property_type (tokens[1]);
                this->meas_uncertainty.most_responsive_wavelength = std::stof (tokens[2]);
            }
        }

        void read_eye_csv_mirror_section_line (const std::string& line)
        {
            if (line.find ("Mirror_param") == 0) { return; } // ignore header

            std::vector<std::string> tokens = sm::util::string_to_vector (line, ",");
            if (tokens.size() != 2) { // Note hardcoded format. 2 columns expected; Mirror_param,value
                throw std::runtime_error ("read_eye_csv_mirror_section_line: incorrect number of cols (expect 2)");
            }

            if (this->mirrorplanes.empty()) {
                oces::plane p;
                this->mirrorplanes.push_back (p);
            }
            if (tokens[0] == "mirrorplane_0_origin") {
                this->mirrorplanes[0].origin.set_from_str (tokens[1], " ");
            } else if (tokens[0] == "mirrorplane_0_normal") {
                this->mirrorplanes[0].normal.set_from_str (tokens[1], " ");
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

        void output_compound_ray_csv (const std::string& filename)
        {
            std::ofstream fout (filename.c_str(), std::ios::out | std::ios::trunc);
            if (fout.is_open()) {
                for (size_t i = 0; i < this->ommatidia.size(); ++i) {
                    fout << this->ommatidia[i].position.str_comma_separated (' ') << " "
                         << this->ommatidia[i].orientation.str_comma_separated (' ')
                         << " " << this->ommatidia[i].acceptance_angle
                         << " " << std::abs(this->ommatidia[i].focal_offset)
                         << std::endl;
                }
                fout.close();
            }
        }

        void output_compound_ray_csv()
        {
            for (size_t i = 0; i < this->ommatidia.size(); ++i) {
                std::cout << this->ommatidia[i].position.str_comma_separated (' ') << " "
                          << this->ommatidia[i].orientation.str_comma_separated (' ')
                          << " " << this->ommatidia[i].acceptance_angle
                          << " " << std::abs(this->ommatidia[i].focal_offset)
                          << std::endl;
            }
        }

        // Generate the CSV in a format that the biologist would provide this information
        void output_csv_files (const std::string& filename_base)
        {
            if (this->have_ommatidia() == false) {
                // No ommatidia, no files to output.
                return;
            }

            bool have_rhab = this->have_rhabdomes();

            // Outputs several files, one for ommatidia, one for rhabdome/photoreceptor, one for eye/metadata
            std::string omm_filename = filename_base + "_ommatidia.csv";
            std::string rhab_filename = filename_base + "_rhabdomes.csv";
            std::string eye_filename = filename_base + "_eye.csv";
            // std::string head_filename = filename_base + "_head.csv"; // head, too?

            // The per-eye metadata CSV is in col format
            std::ofstream fout_eye (eye_filename.c_str(), std::ios::out | std::ios::trunc);
            if (fout_eye.is_open()) {

                fout_eye << "Property,Type,Uncertainty\n";

                fout_eye << "position," << oces::property_type_to_string (this->prop_types.position)
                         << "," << this->meas_uncertainty.position << '\n'
                         << "orientation," << oces::property_type_to_string (this->prop_types.orientation)
                         << "," << this->meas_uncertainty.orientation << '\n'
                         << "diameter," << oces::property_type_to_string (this->prop_types.diameter)
                         << "," << this->meas_uncertainty.diameter << '\n'
                         << "focal_offset," << oces::property_type_to_string (this->prop_types.focal_offset)
                         << "," << this->meas_uncertainty.focal_offset << '\n'
                         << "acceptance_angle," << oces::property_type_to_string (this->prop_types.acceptance_angle)
                         << "," << this->meas_uncertainty.acceptance_angle << '\n'
                         << "most_responsive_wavelength," << oces::property_type_to_string (this->prop_types.most_responsive_wavelength)
                         << "," << this->meas_uncertainty.most_responsive_wavelength << '\n';

                // Also mirror info
                if (!this->mirrorplanes.empty()) {
                    fout_eye << "\nMirror_param,Value\n";
                    std::uint32_t mi = 0u;
                    for (auto mp : this->mirrorplanes) {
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
            std::uint32_t sz = this->ommatidia.size();
            if (!this->mirrors.empty()) { sz /= 2u; }

            if (fout_omm.is_open() && (!have_rhab || fout_rhab.is_open())) {
                fout_omm << "header_line,ommatidium_index,position_x,position_y,position_z,"
                         << "orientation_x,orientation_y,orientation_z,acceptance_angle,focal_offset,diameter\n";
                if (have_rhab) {
                    fout_rhab << "header_line,rhabdome_index,ommatidium_index,most_responsive_wavelenth\n";
                }
                for (size_t omm_i = 0; omm_i < sz; ++omm_i) {
                    fout_omm << "ommatidium_line," << this->ommatidia[omm_i].id << ","
                             << this->ommatidia[omm_i].position.str_comma_separated (',') << ","
                             << this->ommatidia[omm_i].orientation.str_comma_separated (',')
                             << "," << this->ommatidia[omm_i].acceptance_angle
                             << "," << std::abs(this->ommatidia[omm_i].focal_offset)
                             << "," << this->ommatidia[omm_i].diameter
                             << std::endl;
                    if (have_rhab) {
                        for (size_t rhab_i = 0; rhab_i < this->ommatidia[omm_i].rhabdomes.size(); ++rhab_i) {
                            fout_rhab << "rhabdome_line," << this->ommatidia[omm_i].rhabdomes[rhab_i].id
                                      << "," << this->ommatidia[omm_i].id
                                      << "," << this->ommatidia[omm_i].rhabdomes[rhab_i].pr.most_responsive_wavelength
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

        // Return a vector of ommatidium structures
        std::vector<oces::cray_ommatidium> omm_vector()
        {
            std::vector<oces::cray_ommatidium> rtn (this->ommatidia.size());
            for (size_t i = 0; i < this->ommatidia.size(); ++i) {
                rtn[i] = oces::cray_ommatidium {
                    this->ommatidia[i].position,
                    this->ommatidia[i].orientation,
                    this->ommatidia[i].acceptance_angle,
                    std::abs(this->ommatidia[i].focal_offset)
                };
            }
            return rtn;
        }
    };
}
