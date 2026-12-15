/*
 * Ommatidia data layer class. Similar to mplot::VisualDataModel, but for Ommatidia data.
 */

module;

#include <cstdint>
#include <array>
#include <vector>

export module oces.ommatidia_datamodel;

export import mplot.visualmodel;
export import oces.eye;

export namespace oces
{
    /**
     * A datamodel layer class for VisualModels that visualize the data format used in OCES eyes and
     * compoundray. VisualModels that extend this class have access to: a) a pointer to a vector of
     * Ommatidium data types that give access to the position and orientation of each ommatidium b)
     * pointers to vector and scalar data values for each ommatidium.
     *
     * Compare this class with mplot::VisualDataModel, which does a similar, though more generic
     * job.
     */
    template <std::int32_t glver>
    struct ommatidia_datamodel : public mplot::VisualModel<glver>
    {
        // We require a reinitColours function in derived types
        virtual void reinitColours() = 0;
        // The colours detected by each ommatidium
        std::vector<std::array<float, 3>>* ommData = nullptr;
        // If we are instead rendering scalar data, use scalarData
        std::vector<float>* scalarData = nullptr;
        // The position and orientation of each ommatidium
        std::vector<oces::ommatidium>* ommatidia = nullptr;
        // An optional head mesh
        const mplot::meshgroup* head_mesh = nullptr;
    };
}
