// -*- C++ -*-
module;

#include <iostream>
#include <cstdint>
#include <string>

export module oces.hexeye;

export import sm.mathconst;
export import sm.vvec;
export import sm.vec;
export import sm.mat;
export import sm.hexgrid;
import sm.hexgrid.hdf;
export import sm.bezcurvepath;
import sm.bezcurve;
import sm.algo; // geometry

export import oces.eye;

export namespace oces
{
    // An oces::reader may compute a hex equivalent version of the eye read from file. This struct
    // holds the logic for converting from an eye of arbitrarily placed ommatidia to a hexagonally
    // arranged eye.
    template<typename F=float>
    struct hexeye
    {
        // The hexy eye we create
        oces::eye eye;
        // The flat hexgrid for the first/main eye
        sm::hexgrid<F> hg;
        // The flat hexgrid for the mirror eye (if it exists)
        sm::hexgrid<F> hg_mirr;
        // The 'z' positions of the hexgrid eye (use same for both hg and hg_mirr)
        sm::vvec<F> hg_z;
        // The boundary around the outer-most ommatidia. The eye outline.
        sm::bezcurvepath<F> eye_outline;

        hexeye(){}
        // @refeye: the reference OCES eye from which we are created.
        hexeye (const oces::eye& refeye, const float iod_mult = 1.0f) { this->init (refeye, iod_mult); }

        // Compute the average height, orientation, and other parameters from any point within one
        // hex-spacing (sm::hexgrid::d) of the current hex
        void resample_eye_by_averaging (const sm::vvec<F>& eye_z, sm::vvec<F>& hex_z,
                                        const oces::eye& ref_eye, oces::eye& hex_eye,
                                        const sm::vvec<sm::vec<F, 2>>& coords2)
        {
            // Resize output containers
            hex_z.resize (this->hg.num(), F{0});
            hex_eye.ommatidia.resize (this->hg.num());

            const F d_thresh = this->hg.d;

            // For each hex, find all the close real data and copy the z values/average.
            for (std::uint32_t xi = 0u; xi < this->hg.num(); ++xi) {

                const sm::vec<F, 2> hp = { this->hg.d_x[xi], this->hg.d_y[xi] };

                sm::vvec<std::uint32_t> nearby = {};

                for (std::uint32_t i = 0u; i < coords2.size(); ++i) {
                    const F _d = (hp - coords2[i]).length(); // distance between coord and our hex
                    if (_d < d_thresh) { nearby.push_back (i); }
                }

                // Found nearby points, now use them
                F z_sum = F{0};
                sm::vec<float> o_sum = {};
                float f_sum = 0.0f;
                float d_sum = 0.0f;
                float a_sum = 0.0f;
                for (std::uint32_t i = 0u; i < nearby.size(); ++i) {
                    z_sum += eye_z[nearby[i]];
                    o_sum += ref_eye.ommatidia[nearby[i]].orientation;
                    f_sum += ref_eye.ommatidia[nearby[i]].focal_offset;
                    d_sum += ref_eye.ommatidia[nearby[i]].diameter;
                    a_sum += ref_eye.ommatidia[nearby[i]].acceptance_angle;
                }
                hex_z[xi] = z_sum / nearby.size();
                hex_eye.ommatidia[xi].orientation = o_sum / nearby.size();
                hex_eye.ommatidia[xi].focal_offset = f_sum / nearby.size();
                hex_eye.ommatidia[xi].diameter = d_sum / nearby.size();
                hex_eye.ommatidia[xi].acceptance_angle = a_sum / nearby.size();
            }
        }

        // @refeye: the reference OCES eye from which we are created.  @iod_mult: How many multiples
        // of interommatidial distance should we use to make the hex grid? 1 gives right
        // interommatidial spacing, but usually results in fewer ommatidia than the real eye
        void init (const oces::eye& refeye, const float iod_mult = 1.0f)
        {
            if (refeye.ready == false) {
                std::cerr << "Can't use that reference eye as it is not ready. Returning.\n";
                return;
            }

            // Copy to this eye first
            this->eye = refeye;
            this->eye.ready = false;

            // Set up hex grid. Need mean ommatidial neighbour distance to create the hexgrid, along with the approximate span.
            this->hg.init (refeye.d_mean * iod_mult, refeye.d_max * 2.0f);

            // Now use offset and angle to make a transform for the hexgrid
            F ang = refeye.central_neighbour_angles.min() + sm::mathconst<float>::pi_over_6;
            sm::mat<F, 3> hg_rotation = sm::mat<F, 3>::identity();
            hg_rotation.rotate (sm::vec<F>::uz(), ang);
            this->hg.transform (hg_rotation);

            // Need 2D points for graham scan to find the convex hull of eye_plane_coordinates
            sm::vvec<sm::vec<F, 2>> coords2 (refeye.get_omm_per_eye());
            for (std::uint32_t i = 0; i < refeye.get_omm_per_eye(); ++i) {
                coords2[i] = refeye.eye_plane_coordinates[i].less_one_dim().template as<F>();
            }
            sm::vvec<sm::vec<F, 2>> bnd2 = sm::geometry::graham_scan (coords2);
            sm::vec<F, 2> s = {};
            sm::vec<F, 2> e = {};
            // From bnd2 make up a set of bezcoords to form a bezcurvepath
            for (std::uint32_t i = 1; i < bnd2.size(); ++i) {
                s = bnd2[i - 1];
                e = bnd2[i];
                sm::bezcurve<F> crv (s, e, e, s); // third order, but make it a straight section from bnd2.
                this->eye_outline.add_curve (crv);
            }
            // Add the closing path
            s = bnd2[bnd2.size() - 1];
            e = bnd2[0];
            {
                sm::bezcurve<F> crv (s, e, e, s); // third order, but make it a straight section from bnd2.
                this->eye_outline.add_curve (crv);
            }

            // When we set boundary, we haven't closed the loop.
            this->hg.set_boundary (eye_outline);

            // Now resample eye_plane_coordinates[][2], refeye.directions and refeye.acceptance_angles onto hex containers
            sm::vvec<sm::vec<F>> all_coordinates (refeye.eye_plane_coordinates.size());
            for (std::uint32_t i = 0; i < refeye.eye_plane_coordinates.size(); ++i) {
                all_coordinates[i] = refeye.eye_plane_coordinates[i].template as<F>();
            }

            // start with the z values
            sm::vvec<F> eye_z (all_coordinates.size(), 0.0f);
            coords2.resize (all_coordinates.size());
            for (std::uint32_t i = 0; i < all_coordinates.size(); ++i) {
                const sm::vec<F> crd = all_coordinates[i];
                coords2[i][0] = crd[0];
                coords2[i][1] = crd[1];
                eye_z[i]      = crd[2];
            }

            this->resample_eye_by_averaging (eye_z, this->hg_z, refeye, this->eye, coords2);

            // Build the oces::eye, which means transforming this->hg_z, etc
            this->eye.ommatidia.resize (this->hg.num());
            auto tfm_position = refeye.eye_plane.eye_to_oces;
            for (std::uint32_t i = 0; i < this->hg.num(); ++i) {
                const sm::vec<float> p = {
                    static_cast<float>(this->hg.d_x[i]),
                    static_cast<float>(this->hg.d_y[i]),
                    static_cast<float>(this->hg_z[i])
                };
                this->eye.ommatidia[i].position = (tfm_position * p).less_one_dim();
            }

            if (!this->eye.mirrorplanes.empty()) {
                // Make hg_mirr by reflecting hg correctly.
                // hg_mirr is hg but mirrored across the y-z plane.
                this->hg_mirr = this->hg; // Carries in the rotation transform and the rotated positions
                // Adds the additional reflection transform
                this->hg_mirr.transform (sm::mat<F, 3>::reflection (sm::vec<F, 3>::ux()));
            }

            // Having built one eye, need to generate the mirror positions.
            this->eye.construct_mirror_eye();

            this->eye.postprocess();
        }

        // Save the eye and the hexgrid to files.
        void save (const std::string& filename_base)
        {
            // I've been using the suffix .eye in craysim programs. The format is a comma separated table.
            std::string fname_csv = filename_base + ".heye";
            std::string fname_hdf = filename_base + ".h5";
            this->eye.output_compound_ray_csv (fname_csv);
            std::cout << "Saved hexeye::eye to " << fname_csv << "\n";
            sm::hexgrid_save (this->hg, fname_hdf);
            std::cout << "Saved hexeye::hg to " << fname_hdf << "\n";
        }
    };
}
