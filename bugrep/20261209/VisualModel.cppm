export module mplot.visualmodel;
import sm.vec;

export namespace mplot
{
    struct NavMesh
    {
        void traverse_triangles (sm::vec<float>& tn0)
        {
            tn0.angle();
        }
    };
}
