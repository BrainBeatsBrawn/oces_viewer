// -*- C++ -*-
module;

#include <iostream>
#include <cstdint>
#include <string>

export module oces.writer;

export import oces.eye;

export namespace oces
{
    struct writer
    {
        // Potentially a method of oces::eye? See how complex it gets...
        void write_gltf (const oces::eye& e, const std::string& filename)
        {
            std::cout << "(writeme) write eye with " << e.ommatidia.size() << " ommatidia to " << filename << std::endl;
        }
    };
}
