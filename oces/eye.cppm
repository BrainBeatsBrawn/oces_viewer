// -*- C++ -*-
module;

#include <iostream>
#include <cstdint>
#include <vector>
#include <string>
#include <fstream>
#include <chrono>
#include <map>
#include <set>
#include <cmath>
#include <format>

export module oces.eye;

import sm.mat;
import sm.util;
import sm.geometry;
import sm.centroid;
export import sm.vvec;
export import sm.vec;
export import sm.interval;
import sm.jcv;

export namespace oces
{
    //! A version definition for this OCES implementation
    constexpr std::uint32_t version_major = 0;
    constexpr std::uint32_t version_minor = 1;
    //! Returns a string for the version of the mathplot library
    std::string version_string()
    {
        std::string vers = std::to_string (oces::version_major) + std::string(".") + std::to_string (oces::version_minor);
        return vers;
    }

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
        std::string name = {};
        sm::mat<float, 4> transform = sm::mat<float, 4>::identity();
        sm::vvec<std::uint32_t> indices;
        sm::vvec<sm::vec<float>> positions;
        sm::vvec<sm::vec<float>> normals;
        sm::vvec<sm::vec<float>> colours;
        sm::interval<sm::vec<float>> object_aabb;
        sm::interval<sm::vec<float>> world_aabb;
        std::array<float, 3> single_colour = {0};

        bool empty() const { return this->indices.empty(); }
    };

    // Is the property measured, estimated, derived from measurements? This should be part of OCES.
    // This may want to be omm_measurement, omm_estiamte, omm_derivation, pr_measurement, etc?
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

        // Rhabdome/photoreceptor properties. Choose names that do not clash with ommatidial properties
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

    enum class length_units : std::uint8_t
    {
        unset,
        nm, // nanometers
        um, // micrometers
        mm, // millimeters
        m   // meters. If unset, use this.
    };

    std::int32_t length_units_exponent (const oces::length_units _units)
    {
        std::int32_t exponent = 1;
        if (_units == oces::length_units::m) {
            exponent = 1;
        } else if (_units == oces::length_units::mm) {
            exponent = -3;
        } else if (_units == oces::length_units::um) {
            exponent = -6;
        } else if (_units == oces::length_units::nm) {
            exponent = -9;
        }
        return exponent;
    }

    // By what factor should we multiply a value in _units to get it into metres?
    float length_units_to_m_factor (const oces::length_units _units)
    {
        float factor = 1.0f;
        if (_units == oces::length_units::m) {
            factor = 1.0f;
        } else if (_units == oces::length_units::mm) {
            factor = 0.001f;
        } else if (_units == oces::length_units::um) {
            factor = 0.000001f;
        } else if (_units == oces::length_units::nm) {
            factor = 0.000000001f;
        }
        return factor;
    }

    // By what factor should we multiply a value in metres to get it into _units?
    float m_to_length_units_factor (const oces::length_units _units)
    {
        float factor = 1.0f;
        if (_units == oces::length_units::m) {
            factor = 1.0f;
        } else if (_units == oces::length_units::mm) {
            factor = 1000.0f;
        } else if (_units == oces::length_units::um) {
            factor = 1000000.0f;
        } else if (_units == oces::length_units::nm) {
            factor = 1000000000.0f;
        }
        return factor;
    }

    oces::length_units str_to_length_units (const std::string& ustr)
    {
        oces::length_units _units = oces::length_units::unset;
        if (ustr == "M" || ustr == "m") {
            _units = oces::length_units::m;
        } else if (ustr == "MM" || ustr == "mm") {
            _units = oces::length_units::mm;
        } else if (ustr == "UM" || ustr == "um") {
            _units = oces::length_units::um;
        } else if (ustr == "NM" || ustr == "nm") {
            _units = oces::length_units::nm;
        }
        return _units;
    }

    std::string length_units_to_str (const oces::length_units _units)
    {
        std::string s = "unset";
        if (_units == oces::length_units::m) {
            s = "m";
        } else if (_units == oces::length_units::mm) {
            s = "mm";
        } else if (_units == oces::length_units::um) {
            s = "um";
        } else if (_units == oces::length_units::nm) {
            s = "nm";
        }
        return s;

    }

    // The OCES eye contains the actual data about the ommatidia in the eye (along with an optional
    // head mesh and mirrors). It contains all the information required to re-generate the gltf
    struct eye
    {
        std::string name = "unset";    // e.g. sample1
        std::string species = "unset"; // e.g. Catalyphis velox
        std::chrono::time_point<std::chrono::system_clock> creation_date_time_utc;

        // To deal with different units.
        oces::length_units units = oces::length_units::m;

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

        // From positions, generate an eye mesh model to show the physical shape
        oces::meshgroup eye_mesh;
        oces::meshgroup mirror_eye_mesh;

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

        bool creation_date_initialized() const
        {
            bool date_set = false;
            if (std::chrono::duration_cast<std::chrono::seconds>(this->creation_date_time_utc.time_since_epoch()).count() == 0) {
                date_set = false;
            } else {
                date_set = true;
            }
            return date_set;
        }

        std::string creation_date_str() const
        {
            return std::format ("{:%F %T}", std::chrono::floor<std::chrono::seconds>(this->creation_date_time_utc));
        }

        std::string creation_date_rfc3339() const
        {
            return std::format ("{:%FT%TZ}", std::chrono::floor<std::chrono::seconds>(this->creation_date_time_utc));
        }

        std::int32_t length_units_exponent () const { return oces::length_units_exponent (this->units); }

        float length_units_to_m_factor () const { return oces::length_units_to_m_factor (this->units); }

        float m_to_length_units_factor () const { return oces::m_to_length_units_factor (this->units); }

        void set_length_units (const std::string& ustr)
        {
            oces::length_units _units = str_to_length_units (ustr);
            if (_units == oces::length_units::unset) {
                std::cerr << "Invalid length units string '" << ustr << "', length units remains unchanged.\n";
            } else {
                this->units = _units;
            }
        }

        std::string length_units_str() const
        {
            return oces::length_units_to_str (this->units);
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
            // construct eyemesh after compute_eye_plane
            this->construct_eyemesh(); // using projected data, then unproject.
            if (this->head_mesh.colours.empty()) {
                this->head_mesh.single_colour = {0.345f, 0.122f, 0.082f}; // a reddish colour
            }
            this->compute_central();
            this->ready = true;
        }

        // From positions and orientations, construct an eye mesh - 2.5D voronoi around points.
        void construct_eyemesh()
        {
            if (!this->eye_mesh.empty()) {
                std::cerr << __func__ << ": eye_mesh is not empty, not replacing it.\n";
                return;
            }

            // Use double precision for the mesh to be safe from precision issues
            sm::jcv::manager<double> vorman;

            // Copy 3D points to 2D
            sm::vvec<sm::vec<double, 2>> coords2 (this->eye_plane_coordinates.size());
            sm::vvec<sm::vec<double>> dcoords (this->eye_plane_coordinates.size());
            for (std::uint32_t i = 0u; i < this->eye_plane_coordinates.size(); ++i) {
                dcoords[i] = this->eye_plane_coordinates[i].template as<double>();
                coords2[i] = dcoords[i].less_one_dim();
            }
            auto bnd2centr = sm::algo::centroid (coords2);
            // Find convex hull
            sm::vvec<sm::vec<double, 2>> bnd2 = sm::geometry::graham_scan (coords2);
            std::vector<sm::vec<double>> boundary (bnd2.size());
            // Copy 2D to 3D boundary
            for (std::uint32_t i = 0; i < bnd2.size(); ++i) {
                boundary[i] = bnd2[i].plus_one_dim();
                // Add border
                sm::vec<double, 2> brd = bnd2[i] - bnd2centr; // border vector from centroid to point
                brd *= 0.02f;
                boundary[i] += brd.plus_one_dim();
            }
            vorman.diagram_generate (dcoords, boundary);

            if (static_cast<std::uint32_t>(vorman.diagram_numsites()) == 0) {
                if (boundary.empty()) {
                    std::cerr << "Empty boundary and empty voronoi diagram. Returning with no eye mesh\n";
                } else {
                    std::cerr << "numsites == 0. Returning with no eye mesh\n";
                }
                return;
            }

            this->voronoi_2point5 (vorman);

            // Now apply the transformation to get the eye mesh back to the right location (that is, not centred on the origin)
            this->eye_mesh.transform = this->eye_plane.eye_to_oces;
            this->eye_mesh.single_colour = { 0.567f, 0.587f, 0.24f }; // a yellowish colour for the eye mesh
            if (!this->mirrors.empty()) {
                // Finally, copy into another mesh for the mirror eye
                this->mirror_eye_mesh = this->eye_mesh;
                this->mirror_eye_mesh.transform = this->mirrors[0] * this->eye_plane.eye_to_oces;
            }
        }

        // Need a vec comparison function for a std::set of sm::vec or a std::map with a sm::vec key. See:
        // https://sebsjames.github.io/maths/ref/vec/#using-smvec-as-a-key-in-stdmap-or-within-an-stdset
        struct veccmp
        {
            static constexpr std::int32_t n_epsilons = 0;
            bool operator()(sm::vec<double> a, sm::vec<double> b) const
            {
                return a.lexical_lessthan_beyond_epsilon (b, n_epsilons);
            }
        };

        // Scan through the Voronoi cell 'sites' and 'edges' to re-assign z
        // values in the edges. See mplot::VoronoiVisual for original implementation (and more notes)
        void voronoi_2point5 (sm::jcv::manager<double>& vorman)
        {
            // We obtain access to the Voronoi cell sites:
            const sm::jcv::site<double>* sites = vorman.diagram_get_sites();

            // Mapping edge end-point locations to a container of adjacent cell centres
            std::map<sm::vec<double, 3>, std::set<sm::vec<double, 3>, veccmp>, veccmp> edge_pos_centres;
            // Mapping same edge end-point locations to the averate z value of the adjacent cell centres
            std::map<sm::vec<double, 3>, double, veccmp> edge_end_zsums;

            for (std::int32_t i = 0; i < vorman.diagram_numsites(); ++i) {

                // We have the current edge_1, the next edge_2 and the previous edge_0
                const sm::jcv::site<double>* site = &sites[i];
                sm::jcv::graphedge<double>* edge_first = site->edges; // The very first edge
                sm::jcv::graphedge<double>* edge_1 = edge_first;
                sm::jcv::graphedge<double>* edge_2 = edge_first;
                sm::jcv::graphedge<double>* edge_0 = edge_first;
                while (edge_0->next) { edge_0 = edge_0->next; }

                while (edge_1) {

                    // Set z to 0. Should be done in jcvoronoi, but haven't found out how
                    edge_1->pos[0][2] = 0.0;
                    edge_1->pos[1][2] = 0.0;

                    edge_2 = edge_1->next ? edge_1->next : edge_first;
                    // edge_0 already set

                    // populate the edge_pos_centres map. Known issue: In some cases, outer edges
                    // have only 1 site at 1 of their ends. This makes it a problem to
                    // compute the correct z value for the end with no site. The
                    // solution would be to modify the jcvoronoi algorithm to populate
                    // both ends of all edges with additional logic.
                    for (std::uint32_t j = 0; j < 2; ++j) {
                        if (edge_1->edge_->sites[j]) {
                            edge_pos_centres[edge_1->pos[1]].insert (edge_1->edge_->sites[j]->p);
                            edge_pos_centres[edge_1->pos[0]].insert (edge_1->edge_->sites[j]->p);
                        }
                        // By definition, cellcentres_1 also gets edge_2 sites...
                        if (edge_2->edge_->sites[j]) {
                            edge_pos_centres[edge_1->pos[1]].insert (edge_2->edge_->sites[j]->p);
                        }
                        // and cellcentres_0 gets edge_0 sites
                        if (edge_0->edge_->sites[j]) {
                            edge_pos_centres[edge_1->pos[0]].insert (edge_0->edge_->sites[j]->p);
                        }
                    }

                    // Prepare for next loop
                    edge_0 = edge_1;
                    edge_1 = edge_1->next;
                }
            } // finished reassignment of z values

            // From edge_pos_centres, compute zsums for edge_end_zsums
            for (auto epc : edge_pos_centres) {
                double zsum = 0.0f;
                // cce: centres clustered-around edge
                for (auto cce : epc.second) { zsum += cce[2]; }
                if (epc.second.size() != 0) {
                    edge_end_zsums[epc.first] = zsum / epc.second.size();
                } // else do nothing
            }

            // Now go through edge_end_zsums and edges and update z values
            for (std::int32_t i = 0; i < vorman.diagram_numsites(); ++i) {
                const sm::jcv::site<double>* site = &sites[i];
                sm::jcv::graphedge<double>* edge_1 = site->edges; // The very first edge
                while (edge_1) {
                    // For each edge, set z from the map
                    double zsum0 = 0.0;
                    double zsum1 = 0.0;
                    try {
                        zsum0 = edge_end_zsums.at(edge_1->pos[0]);
                    } catch (const std::out_of_range& e) {
                        std::cerr << "For edge_1: " << edge_1->pos[0] << " --- " <<  edge_1->pos[1] << std::endl;
                        std::cerr << "(zsum0) no edge_end_zsums.at (" << edge_1->pos[0] << ")\n";
                    }
                    try {
                        zsum1 = edge_end_zsums.at(edge_1->pos[1]);
                    } catch (const std::out_of_range& e) {
                        std::cerr << "For edge_1: " << edge_1->pos[0] << " --- " <<  edge_1->pos[1] << std::endl;
                        std::cerr << "(zsum1) no edge_end_zsums.at (" << edge_1->pos[1] << ")\n";
                    }
                    //std::cout << "zsum0 = " << zsum0 << " and zsum1 = " << zsum1 << std::endl;
                    edge_1->pos[0][2] = zsum0;
                    edge_1->pos[1][2] = zsum1;
                    edge_1 = edge_1->next;
                }
            }

            // To draw triangles iterate over the 'sites' and get the edges
            // 'data direction' is always z in this application
            for (std::int32_t i = 0; i < vorman.diagram_numsites(); ++i) {
                const sm::jcv::site<double>* site = &sites[i];
                const sm::jcv::graphedge<double>* e = site->edges;
                while (e) {
                    this->compute_triangle (site->p, e->pos[0], e->pos[1], this->eye_mesh, this->eye_plane_orientation[site->index]);
                    e = e->next;
                }
            }

            if (static_cast<std::uint32_t>(vorman.diagram_numsites()) != this->eye_plane_coordinates.size()) {
                std::cerr << "WARNING: numsites (" << vorman.diagram_numsites() << ") != ncoords (" << this->eye_plane_coordinates.size() << ")?!?!\n";
            }
        }

        //! Compute a triangle from 3 arbitrary corners, and add to the meshgroup @mg. Provide a
        //! normal vector nrm
        void compute_triangle (sm::vec<double> c1, sm::vec<double> c2, sm::vec<double> c3,
                               oces::meshgroup& mg, sm::vec<float> nrm)
        {
            // Push corner vertices
            mg.positions.push_back (c1.template as<float>());
            mg.positions.push_back (c2.template as<float>());
            mg.positions.push_back (c3.template as<float>());
            // Normals
            nrm.renormalize();
            for (std::uint32_t i = 0; i < 3u; ++i) {
                this->eye_mesh.normals.push_back (nrm);
            }
            std::uint32_t idx = 0u;
            if (!this->eye_mesh.indices.empty()) { idx = this->eye_mesh.indices.back() + 1u; }
            mg.indices.push_back (idx++);
            mg.indices.push_back (idx++);
            mg.indices.push_back (idx++);
        }

        void compute_triangle (sm::vec<double> c1, sm::vec<double> c2, sm::vec<double> c3, oces::meshgroup& mg)
        {
            sm::vec<double> u1 = c1 - c2;
            sm::vec<double> u2 = c2 - c3;
            // v is the face normal
            sm::vec<double> v = u1.cross (u2);
            sm::vec<float> vf = v.template as<float>();

            vf.renormalize();
            // Push corner vertices
            mg.positions.push_back (c1.template as<float>());
            mg.positions.push_back (c2.template as<float>());
            mg.positions.push_back (c3.template as<float>());
            // Normals
            for (std::uint32_t i = 0; i < 3u; ++i) {
                this->eye_mesh.normals.push_back (vf);
            }

            std::uint32_t idx = 0u;
            if (!this->eye_mesh.indices.empty()) { idx = this->eye_mesh.indices.back() + 1u; }
            mg.indices.push_back (idx++);
            mg.indices.push_back (idx++);
            mg.indices.push_back (idx++);
        }

        // Make the mirror eye by reflecting the positions, orientations (etc), appending new values onto this->position, etc.
        void construct_mirror_eye()
        {
            if (!this->mirrorplanes.empty()) {

                this->mirrors.clear();

                // Get size for one eye
                std::size_t sz = this->ommatidia.size();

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
