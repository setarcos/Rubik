#include <GL/glew.h>
#include <glm/glm.hpp>

class OneCube
{
    private:
        GLuint vbo;
        float px, py, pz;
        glm::mat4 angle;
        GLuint theta;
        GLsizei vcount;

    public:
        OneCube(float x, float y, float z);
        ~OneCube(void);

        void Init(GLuint m);
        void Render();
        void AddAngle(const glm::mat4& a);
        void SetAngle(const glm::mat4& a);
        void FitAngle(void);
        // The turns this cubie has accumulated.
        const glm::mat4& Angle(void) const;
        // Face colour (U, D, L, R, F, B = 0..5) shown towards a world axis.
        unsigned char StickerToward(const int dir[3]) const;
};
