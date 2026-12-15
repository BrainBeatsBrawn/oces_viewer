/*
 * Read OCES file then display with mathplot and craysim::compoundray::EyeVisual
 */

#include <memory>
#include <format>
#include <iostream>
#include <string>
#define ARGS_NOEXCEPT 1
#include <args/args.hxx> // github.com/Taywee/args

import oces.reader;
import mplot.visual;
import mplot.spherevisual;
import mplot.colourbarvisual;
import mplot.coordarrows;
import mplot.quivervisual;
import mplot.planevisual;
import mplot.vectorvisual;
import mplot.scattervisual;
import mplot.hexgridvisual;
import mplot.txtvisual;
import mplot.lengthscalevisual;
import mplot.verticesvisual;
import mplot.bezcurvepathvisual;
import craysim.compoundray.eyevisual;
import sm.flags;
import sm.centroid;

// Enumerate our view options
enum class viewopts : std::uint32_t
{
    show_fov,
    show_proj_fov,
    show_sphere,
    show_twod,
    show_rays,
    show_head,
    show_origin,
    show_text,
    show_hexequiv,      // show the hex-equivalent constructions at the origin for debug
    show_hexequiv_mirr, // show the mirror of the hex-equiv constructions
    show_eye_mesh,      // The Voronoi eye_mesh and its mirror, if available
    show_ommatidial_spheres,
    needs_update
};

// Extend mplot::Visual for key-commands
struct OcesVisual final : public mplot::Visual<>
{
    // Boilerplate constructor calls Visual constructor
    OcesVisual(int width, int height, const std::string & title) : mplot::Visual<>(width, height, title) {}
    // Boolean flags for what we want to have visible
    sm::flags<viewopts> view_options;
    // An alpha for the eyevisual only
    float eyevisual_alpha = 1.0f;
    // Centre of the projection sphere
    sm::vec<float> pscentre = { 0, 0, 0 };
    // How far to move sphere with each key press
    float psinc = 0.00001f;
    // Projection sphere rotation in radians
    float psr = 0.0f;
    // Projection sphere radius
    float psrad = 0.0f;
    // Projection sphere rotation axis
    sm::vec<float> psrax = { 0, 1, 0 };
    // A shift of the twod representation of the right eye (the purple one in the example velox-head
    // file)
    sm::vec<float> twod_shift = { -0.0005, 0.00075, 0 };
    // What kind of 2D projection?
    std::string projstr = "equirectangular";

protected:
    // Add our key event handling in this extension of mplot::Visual::key_callback_extra
    void key_callback_extra (int key, int /* scancode */, int action, int /* mods */) override
    {
        if (key == mplot::key::v && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_fov); }
        if (key == mplot::key::f && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_proj_fov); }
        if (key == mplot::key::s && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_sphere); }
        if (key == mplot::key::p && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_twod); }
        if (key == mplot::key::y && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_rays); }
        if (key == mplot::key::i && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_head); }
        if (key == mplot::key::z && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_origin); }
        if (key == mplot::key::x && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_hexequiv); }
        if (key == mplot::key::c && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_hexequiv_mirr); }
        if (key == mplot::key::e && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_eye_mesh); }
        if (key == mplot::key::r && action == mplot::keyaction::press) { this->view_options.flip (viewopts::show_ommatidial_spheres); }

        if (key == mplot::key::left && action == mplot::keyaction::press) {
            pscentre[2] -= psinc; // -z
            std::cout << "Projection sphere centre is now: " << pscentre << std::endl;
            this->view_options.set (viewopts::needs_update);
        }
        if (key == mplot::key::right && action == mplot::keyaction::press) {
            pscentre[2] += psinc; // +z
            std::cout << "Projection sphere centre is now: " << pscentre << std::endl;
            this->view_options.set (viewopts::needs_update);
        }
        if (key == mplot::key::up && action == mplot::keyaction::press) {
            pscentre[1] += psinc; // +y
            std::cout << "Projection sphere centre is now: " << pscentre << std::endl;
            this->view_options.set (viewopts::needs_update);
        }
        if (key == mplot::key::down && action == mplot::keyaction::press) {
            pscentre[1] -= psinc; // -y
            std::cout << "Projection sphere centre is now: " << pscentre << std::endl;
            this->view_options.set (viewopts::needs_update);
        }
        if (key == mplot::key::home && action == mplot::keyaction::press) {
            pscentre[0] += psinc; // +x
            std::cout << "Projection sphere centre is now: " << pscentre << std::endl;
            this->view_options.set (viewopts::needs_update);
        }
        if (key == mplot::key::end && action == mplot::keyaction::press) {
            pscentre[0] -= psinc; // -x
            std::cout << "Projection sphere centre is now: " << pscentre << std::endl;
            this->view_options.set (viewopts::needs_update);
        }

        // Add app-specific help output:
        if (key == mplot::key::h && action == mplot::keyaction::press) {
            std::cout << "OCES Viewer key commands:\n";
            std::cout << "v: Toggle FOV\n";
            std::cout << "f: Toggle projected horz/vert FOV\n";
            std::cout << "s: Toggle Sphere\n";
            std::cout << "p: Toggle 2D projection of eye for visualizations\n";
            std::cout << "y: Toggle Rays\n";
            std::cout << "i: Toggle Head\n";
            std::cout << "z: Toggle OCES origin\n";
            std::cout << "cursor keys and home/end: Move projection sphere\n";
        }
    }
};

// Helper to make (and remake) the eye model
craysim::compoundray::EyeVisual<>* make_eye_model (OcesVisual& v, oces::eye* oces_eye,
                                                   std::vector<craysim::compoundray::Ommatidium>* ommatidia,
                                                   std::vector<std::array<float, 3>>* ommatidiaColours,
                                                   craysim::compoundray::EyeVisual<>* ep, const float scale_factor)
{
    if (ep != nullptr) { v.removeVisualModel (ep); }

    // Set a fixed colour for head mesh
    oces_eye->head_mesh.single_colour = {0.345f, 0.122f, 0.082f};

    // Set a fixed colour for eye mesh
    oces_eye->eye_mesh.single_colour = {0.745f, 0.022f, 0.182f};
    oces_eye->mirror_eye_mesh.single_colour = {0.245f, 0.022f, 0.782f};

    auto eyevm = std::make_unique<craysim::compoundray::EyeVisual<>> (sm::vec<>{}, ommatidiaColours, ommatidia);
    eyevm->set_parent (v.get_id());
    eyevm->name = "CompoundRay Eye";
    eyevm->show_cones = true;

    [[maybe_unused]] auto ptype = craysim::compoundray::EyeVisual<>::projection_type::equirectangular; // mercator, equirectangular or cassini
    if (v.projstr.find ("merc") != std::string::npos) {
        ptype = craysim::compoundray::EyeVisual<>::projection_type::mercator;
    } else if (v.projstr.find ("cass") != std::string::npos) {
        ptype = craysim::compoundray::EyeVisual<>::projection_type::cassini;
    }

    // Control the location of the 2D projections (-d option)
    sm::mat<float, 4> twod_tr = sm::mat<float, 4>::identity();
    twod_tr.translate (v.twod_shift);

    if (v.psrad > 0.0f && v.view_options.test (viewopts::show_twod)) {
        // To avoid 2D, don't add spherical projections
        std::cout << "Rotation about axis " << v.psrax << " by amount " << v.psr << " radians\n";
        sm::quaternion<float> psrotn (v.psrax, v.psr);
        eyevm->add_spherical_projection (ptype, twod_tr, v.pscentre, v.psrad, psrotn, 0, oces_eye->ommatidia.size() / 2);
        if (oces_eye->mirrors.empty() == false) {
            sm::vec<> _pscentre = (oces_eye->mirrors[0] * v.pscentre).less_one_dim();

            sm::vec<> twod_shift_left = v.twod_shift;
            twod_shift_left[0] *= -1.0f;
            twod_tr.set_identity();
            twod_tr.translate (twod_shift_left);
            eyevm->add_spherical_projection (ptype, twod_tr, _pscentre, v.psrad, psrotn.invert(),
                                             oces_eye->ommatidia.size() / 2, oces_eye->ommatidia.size());
        }
    }
    eyevm->show_sphere = v.view_options.test (viewopts::show_sphere);
    eyevm->show_rays = v.view_options.test (viewopts::show_rays);
    eyevm->show_cones = false;
    eyevm->border_width = 100 * std::numeric_limits<float>::epsilon();
    eyevm->show_fov = v.view_options.test (viewopts::show_fov);
    eyevm->pre_set_cone_length (0.005f * oces_eye->m_to_length_units_factor());
    // To be a separate model, too
    if (v.view_options.test (viewopts::show_head)) {
        // When reading the head mesh from the gltf, it will always read a meshgroup in units 'meters'.
        mplot::meshgroup head_in_length_units = *reinterpret_cast<mplot::meshgroup*>(&oces_eye->head_mesh);
        head_in_length_units.transform.scale (oces_eye->m_to_length_units_factor());
        eyevm->addMeshgroup (head_in_length_units);
    }
    eyevm->setAlpha (v.eyevisual_alpha);
    eyevm->finalize();

    craysim::compoundray::EyeVisual<>* _ep = v.addVisualModel (eyevm);
    _ep->scaleViewMatrix (scale_factor); // Tiny ant eyes are scaled by a big factor to be in more useable model units
    v.view_options.reset (viewopts::needs_update);
    return _ep;
}

int main (int argc, char** argv)
{
    args::ArgumentParser ap ("OCES viewer", "Have a nice day.");

    args::ValueFlag<std::string> a_fname   (ap, "filepath", "path/to/oces_file.gltf", {'f'});
    args::ValueFlag<float>       a_psrad   (ap, "radius", "The projection sphere radius (numeric value)", {'r'});
    args::ValueFlag<std::string> a_centre  (ap, "centre", "The projection sphere centre (comma separated coordinates)", {'c'});
    args::ValueFlag<std::string> a_psrax   (ap, "psrax", "The projection sphere rotation axis (comma separated coordinates)", {'x'});
    args::ValueFlag<std::string> a_2dshift (ap, "twodshift", "A translation of the 2d right eye (comma separated coordinates, mirrored for left eye)", {'d'});
    args::ValueFlag<float>       a_psr  (ap, "psr", "The projection sphere rotation radians (numeric value)", {'o'});
    args::ValueFlag<std::string> a_proj (ap, "proj", "The projection type (equirectangular, mercator or cassini)", {'p'});
    args::Flag a_fov (ap, "fov", "Show field of view with acceptance angle cones", {'v', "fov"});
    args::Flag a_verbose (ap, "verbose", "Print ommatidial positions and orientations to stdout", {'V', "verbose"});
    args::Flag a_hidemirror (ap, "hidemirror", "Hide the mirrored eye", {'H', "hidemirror"});
    args::Flag a_hidehead (ap, "hidehead", "Hide the head, even if it was read from OCES file", {'i', "hidehead"});
    args::Flag a_showsphere (ap, "showsphere", "Show the 2D projection sphere", {'s', "showsphere"});
    args::Flag a_showrays (ap, "showrays", "Show the 2D ommatidia projection rays", {'y', "showrays"});
    args::Flag a_showorigin (ap, "showorigin", "Show coordinate arrows in-scene at the OCES origin", {'z', "showorigin"});
    args::Flag a_showtext (ap, "showtext", "Show metadata text", {'t', "showtext"});
    args::Flag a_hexy (ap, "hexy", "After reading the OCES eye, convert to the hexagonal equivalent before visualizing", {'6', "hexy"});

    ap.ParseCLI (argc, argv);

    std::string filename = "";
    if (a_fname) {
        filename = args::get (a_fname);
    } else {
        std::cerr << ap;
        return -1;
    }

    // Read glTF (or CSV)
    oces::reader_base* p_oces_reader = nullptr;
    std::unique_ptr<oces::reader> oces_reader;
    std::unique_ptr<oces::csv::reader> oces_csv_reader;
    if (filename.find (".csv") != std::string::npos) {
        oces_csv_reader = std::make_unique<oces::csv::reader> (filename, (a_hidemirror ? true : false));
        if (oces_csv_reader->read_success == false) {
            std::cerr << "oces::csv_reader::read_success = false. Failed to read glTF file " << filename << "\n";
            return -1;
        }
        p_oces_reader = oces_csv_reader.get();
    } else { // gltf
        oces_reader = std::make_unique<oces::reader> (filename, (a_hidemirror ? true : false));
        if (oces_reader->read_success == false) {
            std::cerr << "oces::reader::read_success = false. Failed to read glTF file " << filename << "\n";
            return -1;
        }
        p_oces_reader = oces_reader.get();
    }

    float scale_factor = 1000.0f * p_oces_reader->eye.length_units_to_m_factor();
    std::cout << "Scale factor to make models a suitable size: " << scale_factor << std::endl;

    // if user gave -6 option, then convert to hexagonal equivalent
    if (a_hexy) {
        p_oces_reader->setup_hexeye();
        std::cout << "Created hex-equivalent eye with " << p_oces_reader->heye.hg.num()
                  << " hexagonal elements ('hexy ommatidia')\n";
        std::cout << "and " << p_oces_reader->heye.hg_mirr.num()
                  << " mirror hexy ommatidia\n";
    }

    // Now view
    auto v = OcesVisual(1024, 768, "craysim::compoundray::EyeVisual");
    v.lightingEffects (true);

    // Set some options in OcesVisual
    if (a_psrad) {
        v.psrad = args::get (a_psrad);
        std::cerr << "User-supplied projection sphere radius: " << v.psrad << std::endl;
    }

    if (a_centre) {
        v.pscentre.set_from (args::get (a_centre));
        std::cerr << "User-supplied projection sphere centre: " << v.pscentre << std::endl;
    }

    if (a_psrax) {
        v.psrax.set_from (args::get (a_psrax));
        std::cerr << "User-supplied projection rotation axis: " << v.psrax << std::endl;
    }

    if (a_2dshift) {
        v.twod_shift.set_from (args::get (a_2dshift));
        std::cerr << "User-supplied 2D eye shift: " << v.twod_shift << std::endl;
    } else {
        // If no user input, convert our default (which is in m) to the user's own units
        v.twod_shift *= p_oces_reader->eye.m_to_length_units_factor();
    }

    if (a_psr) {
        v.psr = args::get (a_psr);
        std::cerr << "User-supplied projection rotation radians: " << v.psr << std::endl;
    }

    if (a_proj) {
        v.projstr = args::get (a_proj);
        std::cerr << "User-supplied projection type: " << v.projstr << std::endl;
    }

    // Copy cmd line options into v
    v.view_options.set (viewopts::show_fov, (a_fov ? true : false));
    v.view_options.set (viewopts::show_proj_fov, (a_fov ? true : false)); // use a_fov here, too
    v.view_options.set (viewopts::show_rays, (a_showrays ? true : false));
    v.view_options.set (viewopts::show_sphere, (a_showsphere ? true : false));
    v.view_options.set (viewopts::show_head, (a_hidehead ? false : true));
    v.view_options.set (viewopts::show_twod, (a_psrad ? true : false));
    v.view_options.set (viewopts::show_origin, (a_showorigin ? true : false));
    v.view_options.set (viewopts::show_text, (a_showtext ? true : false));
    // A couple of view options not available at cmd line
    v.view_options.set (viewopts::show_hexequiv, true);
    v.view_options.set (viewopts::show_hexequiv_mirr, false);

    // We read the information from the eye file into a vector of Ommatidium objects.  Ommatidium is
    // defined in "cameras/CompoundEyeDataTypes.h" in compound ray, mplot::Ommatidium is a
    // mplot/Seb's maths style equivalent. It contains 2 3D float vectors and two scalar floating point
    // values.
    auto ommatidia = std::make_unique<std::vector<craysim::compoundray::Ommatidium>>();
    std::vector<std::array<float, 3>> ommatidiaColours;

    // Get a pointer to the main eye from the reader (may be original or the hexy eye)
    oces::eye* peye = p_oces_reader->get_eye();

    // Copy data into the ommatidia data structure
    ommatidia->resize (peye->ommatidia.size());
    std::cerr << "Copying " << peye->ommatidia.size() << " ommatidia\n";
    for (size_t i = 0; i < peye->ommatidia.size(); ++i) {
        (*ommatidia)[i].relativePosition = peye->ommatidia[i].position;
        (*ommatidia)[i].relativeDirection = peye->ommatidia[i].orientation;
        (*ommatidia)[i].focalPointOffset = peye->ommatidia[i].focal_offset;
        (*ommatidia)[i].acceptanceAngleRadians = peye->ommatidia[i].acceptance_angle;
    }
    if (a_verbose) {
        for (size_t i = 0; i < peye->ommatidia.size(); ++i) {
            std::cout << "ommatidium[" << i << "]: posn = " <<  peye->ommatidia[i].position
                      << ",  orientn = " << peye->ommatidia[i].orientation
                      << ",  fo = " << peye->ommatidia[i].focal_offset
                      << ",  aa = " << peye->ommatidia[i].acceptance_angle
                      << std::endl;
        }
    }

    // Make some dummy data to demo the eye
    sm::vvec<float> ommatidiaData;
    ommatidiaData.linspace (0, 1, ommatidia->size());
    // Colour it with a colour map
    mplot::ColourMap cm (mplot::ColourMapType::Plasma);
    ommatidiaColours.resize (ommatidia->size());
    for (size_t i = 0; i < ommatidia->size(); ++i) {
        ommatidiaColours[i] = cm.convert (ommatidiaData[i]);
    }

    // Coordinate arrows for OCES origin
    auto origin_ca = std::make_unique<mplot::CoordArrows<>> (sm::vec<>{});
    origin_ca->set_parent (v.get_id());
    origin_ca->em = 0.0f;
    float len = 2.0f;
    origin_ca->lengths = { len, len, len };
    origin_ca->thickness = 0.1f;
    origin_ca->endsphere_size = 0.02f;
    origin_ca->finalize();
    auto oces_origin = v.addVisualModel (origin_ca);
    oces_origin->setHide (v.view_options.test (viewopts::show_origin) == false);

    // Quivers for projected angles
    auto qvh = std::make_unique<mplot::QuiverVisual<float>>(&peye->h_plane_position, sm::vec<>{-7, 0, 0},
                                                            &peye->h_plane_orientation,
                                                            mplot::ColourMapType::MonochromeGreen);
    qvh->set_parent (v.get_id());
    qvh->quiver_length_gain = 4.0f;
    qvh->quiver_thickness_gain = 0.005f;
    qvh->addLabel (std::format ("Horz FOV: {:.2f}{}",
                                (peye->horz_fov * sm::mathconst<float>::rad2deg),
                                mplot::unicode::toUtf8(mplot::unicode::degreesign)),
                   sm::vec<float>{-4,0,4}, mplot::TextFeatures(0.12f));
    qvh->finalize();
    auto qvhp_h = v.addVisualModel (qvh);
    qvhp_h->setHide (v.view_options.test (viewopts::show_proj_fov) == false);

    qvh = std::make_unique<mplot::QuiverVisual<float>>(&peye->v_plane_position, sm::vec<>{-7, 0, 0},
                                                       &peye->v_plane_orientation,
                                                       mplot::ColourMapType::MonochromeRed);
    qvh->set_parent (v.get_id());
    qvh->quiver_length_gain = 4.0f;
    qvh->quiver_thickness_gain = 0.005f;
    qvh->addLabel (std::format ("Vert FOV: {:.2f}{}",
                                (peye->vert_fov * sm::mathconst<float>::rad2deg),
                                mplot::unicode::toUtf8(mplot::unicode::degreesign)),
                   sm::vec<float>{-4,3,0}, mplot::TextFeatures(0.12f));
    qvh->finalize();
    auto qvhp_v = v.addVisualModel (qvh);
    qvhp_v->setHide (v.view_options.test (viewopts::show_proj_fov) == false);

    auto ep = make_eye_model (v, peye, ommatidia.get(), &ommatidiaColours, nullptr, scale_factor);

    sm::vec<sm::interval<float>, 3> extn = ep->extents();
    std::cout << "Eyemodel extents: " << extn << std::endl; // 1000 times less than they really appear

    // Place a colour bar for the ommtidia index
    float cb_x = extn[0].max * scale_factor;
    // Line it up with the TxtVisual
    std::cout << "cb_x = " << cb_x << std::endl;
    if (cb_x < 1.0f) { cb_x = 1.0f; }

    auto cbv = std::make_unique<mplot::ColourBarVisual<float>>(sm::vec<>{cb_x, extn[1].min * scale_factor, 0.0f});
    cbv->set_parent (v.get_id());
    cbv->orientation = mplot::colourbar_orientation::horizontal;
    cbv->tickside = mplot::colourbar_tickside::right_or_below;
    cbv->cm = cm;
    cbv->width = 0.08f;
    cbv->length = 0.5f;
    cbv->tf.fontsize = 0.04f;
    cbv->scale.compute_scaling (0.0f, static_cast<float>(ommatidia->size() - 1));
    cbv->addLabel ("Omm. index 0-" + std::to_string (ommatidia->size() - 1),
                   sm::vec<>{0, 0.15f, 0}, mplot::TextFeatures(0.05f));
    cbv->finalize();
    auto cbvp = v.addVisualModel (cbv);
    cbvp->setHide (v.view_options.test (viewopts::show_fov) == true);

    // Show metadata text
    auto tv = std::make_unique<mplot::TxtVisual<>> (std::format ("species: {}\nname: {}\nLength units: {}\ncreationDatetime: {}",
                                                                 p_oces_reader->eye.species,
                                                                 p_oces_reader->eye.name,
                                                                 p_oces_reader->eye.length_units_str(),
                                                                 p_oces_reader->eye.creation_date_str()),
                                                    sm::vec<float>{1.0f, 0.0f, 0.0f}, mplot::TextFeatures (0.04f));
    tv->set_parent (v.get_id());
    tv->tf.line_spacing = 1.8f; // larger than the default 1.4f
    tv->twodimensional (true);
    tv->finalize();
    auto tvp = v.addVisualModel (tv);
    tvp->setHide (v.view_options.test (viewopts::show_text) == true);

    mplot::ScatterVisual<float>* hex_sv_p = nullptr;
    mplot::ScatterVisual<float>* hex_sv_cent_p = nullptr;
    mplot::HexGridVisual<float>* hex_hgv_p = nullptr;
    mplot::HexGridVisual<float>* hex_hgv_mirr_p = nullptr;
    mplot::BezCurvePathVisual<float, 3>* hex_bcv_p = nullptr;

    if (a_hexy) {
        // Draw objects used to convert to hexgrid

        constexpr bool show_eye_plane = false;
        if constexpr (show_eye_plane) {
            // The scaling factor is that used to scale the ant eye
            auto pvm = std::make_unique<mplot::PlaneVisual<>>(scale_factor * p_oces_reader->eye.eye_plane.p.origin);
            pvm->set_parent (v.get_id());
            pvm->normal = p_oces_reader->eye.eye_plane.p.normal;
            pvm->show_normal = false;
            pvm->colour = mplot::colour::grey70;
            pvm->dim1 = 1.0;
            pvm->setAlpha (0.5f);
            pvm->finalize();
            v.addVisualModel (pvm);
        }

        sm::vvec<float> zdata (p_oces_reader->eye.eye_plane_coordinates.size());
        for (std::uint32_t i = 0; i < zdata.size(); ++i) {
            zdata[i] = p_oces_reader->eye.eye_plane_coordinates[i][2];
        }
        auto sv = std::make_unique<mplot::ScatterVisual<float>> (sm::vec<>{});
        sv->set_parent (v.get_id());
        sv->setDataCoords (&p_oces_reader->eye.eye_plane_coordinates);
        sv->setScalarData (&zdata);
        sv->radiusFixed = 0.000001f;
        sv->cm.setType (mplot::ColourMapType::Jet);
        sv->finalize();
        sv->scaleViewMatrix (scale_factor); // Tiny ant eyes are scaled by a big factor to be in more useable model units
        sv->setAlpha (0.5f);
        hex_sv_p = v.addVisualModel (sv);
        hex_sv_p->setHide (v.view_options.test (viewopts::show_hexequiv) == false);

        // Just the central omms
        sm::vvec<sm::vec<float>> c_omms;
        auto thecentroid = sm::algo::centroid (p_oces_reader->eye.eye_plane_coordinates);
        c_omms.push_back (thecentroid);
        c_omms.push_back (p_oces_reader->heye.eye.eye_plane_coordinates[p_oces_reader->eye.central_omm]);
        for (std::uint32_t k = 0; k < 6; ++k) {
            c_omms.push_back (p_oces_reader->eye.central_neighbours[k]);
        }
        sm::vvec<float> c_ommsz (c_omms.size(), 0.0f);
        c_ommsz[0] = 1.0f; // yellow centroid
        c_ommsz[1] = 0.66f; // orange central omm
        sv = std::make_unique<mplot::ScatterVisual<float>> (sm::vec<>{});
        sv->set_parent (v.get_id());
        sv->setDataCoords (&c_omms);
        sv->setScalarData (&c_ommsz);
        sv->radiusFixed = 0.0000015f;
        sv->cm.setType (mplot::ColourMapType::Plasma);
        sv->finalize();
        sv->scaleViewMatrix (scale_factor);
        hex_sv_cent_p = v.addVisualModel (sv);
        hex_sv_cent_p->setHide (v.view_options.test (viewopts::show_hexequiv) == false);

        // Add a HexGridVisual to display the computed HexGrid next to the eye plane coordinates
        auto hgv = std::make_unique<mplot::HexGridVisual<float>>(&p_oces_reader->heye.hg, sm::vec<>{});
        hgv->set_parent (v.get_id());
        hgv->cm.setType (mplot::ColourMapType::Ice);
        hgv->setScalarData (&p_oces_reader->heye.hg_z);
        hgv->showboundary = true;
        hgv->hexVisMode = mplot::HexVisMode::HexInterp;
        hgv->finalize();
        hgv->scaleViewMatrix (scale_factor);
        hex_hgv_p = v.addVisualModel (hgv);
        hex_hgv_p->setHide (v.view_options.test (viewopts::show_hexequiv) == false);

        // Show the boundary that we found
        auto bcpv = std::make_unique<mplot::BezCurvePathVisual<float, 3>> (sm::vec<>{});
        bcpv->set_parent (v.get_id());
        bcpv->bcp = &p_oces_reader->heye.eye_outline;
        bcpv->path_is_loop = true;
        bcpv->z = p_oces_reader->heye.hg_z.range().min;
        bcpv->step  = 0.00001f;
        bcpv->width = bcpv->step / 5.0f;
        bcpv->finalize();
        bcpv->scaleViewMatrix (scale_factor);
        hex_bcv_p = v.addVisualModel (bcpv);
        hex_bcv_p->setHide (v.view_options.test (viewopts::show_hexequiv) == false);

        // Add a HexGridVisual to display the mirror-eye's hexgrid
        hgv = std::make_unique<mplot::HexGridVisual<float>>(&p_oces_reader->heye.hg_mirr, sm::vec<>{});
        hgv->set_parent (v.get_id());
        hgv->cm.setType (mplot::ColourMapType::Plasma);
        hgv->setScalarData (&p_oces_reader->heye.hg_z);
        hgv->hexVisMode = mplot::HexVisMode::HexInterp;
        hgv->finalize();
        hgv->scaleViewMatrix (scale_factor);
        hex_hgv_mirr_p = v.addVisualModel (hgv);
        hex_hgv_mirr_p->setHide (v.view_options.test (viewopts::show_hexequiv_mirr) == false);

    } // end of constructions used to generate hexeye

    // If in show-the-mesh mode add these:
    mplot::VerticesVisual<>* eye_mesh_ptr = nullptr;
    if (p_oces_reader->eye.eye_mesh.empty() == false) {
        auto emgv1 = std::make_unique<mplot::VerticesVisual<>> (*reinterpret_cast<mplot::meshgroup*>(&p_oces_reader->eye.eye_mesh));
        emgv1->set_parent (v.get_id());
        emgv1->finalize();
        emgv1->prescaleViewMatrix (scale_factor);
        eye_mesh_ptr = v.addVisualModel (emgv1);
        eye_mesh_ptr->setHide (v.view_options.test (viewopts::show_eye_mesh) == false);
    }
    mplot::VerticesVisual<>* mirr_eye_mesh_ptr = nullptr;
    if (p_oces_reader->eye.mirror_eye_mesh.empty() == false) {
        auto emgv2 = std::make_unique<mplot::VerticesVisual<>> (*reinterpret_cast<mplot::meshgroup*>(&p_oces_reader->eye.mirror_eye_mesh));
        emgv2->set_parent (v.get_id());
        emgv2->finalize();
        emgv2->prescaleViewMatrix (scale_factor);
        mirr_eye_mesh_ptr = v.addVisualModel (emgv2);
        mirr_eye_mesh_ptr->setHide (v.view_options.test (viewopts::show_eye_mesh) == false);
    }

    sm::vvec<sm::vec<float>> omm_posns (p_oces_reader->eye.ommatidia.size());
    for (std::uint32_t i = 0; i < omm_posns.size(); ++i) {
        omm_posns[i] = p_oces_reader->eye.ommatidia[i].position;
    }
    auto osv = std::make_unique<mplot::ScatterVisual<float>> (sm::vec<>{});
    osv->set_parent (v.get_id());
    osv->setDataCoords (&omm_posns);
    osv->radiusFixed = 0.000002f;
    osv->cm.setType (mplot::ColourMapType::Jet);
    osv->finalize();
    osv->scaleViewMatrix (scale_factor);
    osv->setAlpha (0.8f);
    auto tsph_p = v.addVisualModel (osv);
    tsph_p->setHide (v.view_options.test (viewopts::show_ommatidial_spheres) == false);

    // For a length scale, we show 0.5 mm?
    const float rep_dist = 0.0005 * peye->m_to_length_units_factor();
    const std::string lstr = std::format("{} {}", rep_dist, peye->length_units_str());
    auto lsv = std::make_unique<mplot::LengthscaleVisual<>> (sm::vec<float>{1.0f, 0.2f, 0.0f});
    lsv->set_parent (v.get_id());
    lsv->twodimensional (true);
    lsv->width = 0.015f;
    lsv->scene_to_units_scale.compute_scaling (0.0f, scale_factor);
    lsv->represented_distance = rep_dist; // 0.5 mm in our units
    lsv->label = lstr;
    lsv->text_features = mplot::TextFeatures(0.05f);
    lsv->finalize();
    v.addVisualModel (lsv);

    // Info output to stdout
    auto aar = peye->acceptance_angle_range();
    std::cout << "Acceptance angle range: "
              << (aar.min * sm::mathconst<float>::rad2deg) << " - " << (aar.max * sm::mathconst<float>::rad2deg)
              << ", mean: " << (peye->acceptance_angle_mean() * sm::mathconst<float>::rad2deg) << std::endl;
    std::cout << "Lens diameter range: " << peye->diameter_range()
              << ", mean: " << peye->diameter_mean() << std::endl;

    // Info output to stdout
    oces::eye_side eside = p_oces_reader->eye.get_eye_side();
    std::cout << "The main eye is a ";
    if (eside == oces::eye_side::right) {
        std::cout << "right";
    } else if (eside == oces::eye_side::left) {
        std::cout << "left";
    } else {
        std::cout << "unknown";
    }
    std::cout << " side eye\n";

    sm::flags<viewopts> last_view_options = v.view_options;
    while (!v.readyToFinish()) {
        v.waitevents (0.016);
        if (v.view_options.get() != last_view_options.get()) {
            // Projected quivers and the colourbar are independent VisualModels, so setHide():
            qvhp_h->setHide (v.view_options.test (viewopts::show_proj_fov) == false);
            qvhp_v->setHide (v.view_options.test (viewopts::show_proj_fov) == false);
            cbvp->setHide (v.view_options.test (viewopts::show_fov) == true);
            oces_origin->setHide (v.view_options.test (viewopts::show_origin) == false);
            if (hex_sv_p != nullptr) {
                hex_sv_p->setHide (v.view_options.test (viewopts::show_hexequiv) == false);
                hex_sv_cent_p->setHide (v.view_options.test (viewopts::show_hexequiv) == false);
                hex_hgv_p->setHide (v.view_options.test (viewopts::show_hexequiv) == false);
                hex_bcv_p->setHide (v.view_options.test (viewopts::show_hexequiv) == false);
            }
            if (hex_hgv_mirr_p != nullptr) {
                hex_hgv_mirr_p->setHide (v.view_options.test (viewopts::show_hexequiv_mirr) == false);
            }
            eye_mesh_ptr->setHide (v.view_options.test (viewopts::show_eye_mesh) == false);
            mirr_eye_mesh_ptr->setHide (v.view_options.test (viewopts::show_eye_mesh) == false);
            tsph_p->setHide (v.view_options.test (viewopts::show_ommatidial_spheres) == false);
            // Everything else is part of eyevm.
            if (v.view_options.test (viewopts::show_eye_mesh) == false) {
                v.eyevisual_alpha = 1.0f;
            } else {
                // when we show the eye mesh, reduce the alpha of the eyevisual
                v.eyevisual_alpha = 0.3f;
            }
            ep = make_eye_model (v, peye, ommatidia.get(), &ommatidiaColours, ep, scale_factor);
            last_view_options = v.view_options;
        }
        v.render();
    }

    return 0;
}
