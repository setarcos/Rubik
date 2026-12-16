// Include standard headers
#include <stdio.h>
#include <stdlib.h>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>

// Include GLEW
#include <GL/glew.h>

// Include GLFW
#include <GLFW/glfw3.h>
GLFWwindow* window;

// Include GLM
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
using namespace glm;

#include "cube.hpp"
#include "onecube.hpp"
#include "shader.hpp"
#include "text.hpp"

void rotate_cube(unsigned char* idx, const unsigned char *face)
{
    char tmpcube[2];
    for (int i = 0; i < 2; ++i)
        tmpcube[i] = idx[face[i]];
    for (int i = 0; i < 6; ++i)
        idx[face[i]] = idx[face[i + 2]];
    for (int i = 0; i < 2; ++i)
        idx[face[6 + i]] = tmpcube[i];
}

// Angle to turn this frame, never more than what is left of the turn,
// so a turn always lands exactly on its target regardless of the frame rate.
float turn_step(float angle, float target, float speed, float dt)
{
    float remaining = target - angle;
    float step = speed * dt;
    return step < remaining ? step : remaining;
}

// How far a move of a plan turns, and which way: a whole number of quarter
// turns, the sign saying counter clockwise for positive.
int move_quarters(const FaceMove& m)
{
    return (m.quarter == 2 || m.quarter == -2) ? 2 : 1;
}

int move_way(const FaceMove& m)
{
    return m.quarter > 0 ? 1 : -1;
}

int main( void )
{
    OneCube* cube[26];
    const char cubepos[] ={
        -1, 1, -1, 0, 1, -1, 1, 1, -1,
        -1, 1, 0, 0, 1, 0, 1, 1, 0,
        -1, 1, 1, 0, 1, 1, 1, 1, 1,
        -1, 0, -1, 0, 0, -1, 1, 0, -1,
        -1, 0, 0,          1, 0, 0,
        -1, 0, 1, 0, 0, 1, 1, 0, 1,
        -1, -1, -1, 0, -1, -1, 1, -1, -1,
        -1, -1, 0, 0, -1, 0, 1, -1, 0,
        -1, -1, 1, 0, -1, 1, 1, -1, 1,
    };
    unsigned char cubeidx[26] = {
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
        16, 17, 18, 19, 20, 21, 22, 23, 24, 25};
    const unsigned char cubeface[][9] = {
        {0, 1, 2, 5, 8, 7, 6, 3, 4}, // Top
        {23, 24, 25, 22, 19, 18, 17, 20, 21}, // Bottom
        {0, 3, 6, 14, 23, 20, 17, 9, 12}, // Left
        {8, 5, 2, 11, 19, 22, 25, 16, 13}, // Right
        {6, 7, 8, 16, 25, 24, 23, 14, 15}, // Front
        {17, 18, 19, 11, 2, 1, 0, 9, 10}, // Back
    };
    const float turn_speed = glm::radians(180.0f); // degrees per second
    const float plan_speed = glm::radians(360.0f); // a scramble or a solution
    // Initialise GLFW
    if( !glfwInit() )
    {
        fprintf( stderr, "Failed to initialize GLFW\n" );
        return -1;
    }

    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE); // To make MacOS happy; should not be needed
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Open a window and create its OpenGL context
    window = glfwCreateWindow( 1024, 768, "Rubik's Cube", NULL, NULL);
    if( window == NULL ){
        fprintf( stderr, "Failed to open GLFW window.\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    // Initialize GLEW
    glewExperimental = true; // Needed for core profile
    GLenum glewStatus = glewInit();
#ifdef GLEW_ERROR_NO_GLX_DISPLAY
    // GLEW 2.2.0 with libglvnd reports this even though the context is fine
    if (glewStatus == GLEW_ERROR_NO_GLX_DISPLAY)
        glewStatus = GLEW_OK;
#endif
    if (glewStatus != GLEW_OK) {
        fprintf(stderr, "Failed to initialize GLEW: %s\n",
                glewGetErrorString(glewStatus));
        glfwTerminate();
        return -1;
    }

    //glfwSetInputMode(window, GLFW_STICKY_KEYS, GL_FALSE);

    // Dark blue background
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

    // Enable depth test
    glEnable(GL_DEPTH_TEST);
    // Accept fragment if it closer to the camera than the former one
    glDepthFunc(GL_LESS);

    GLuint VertexArrayID;
    glGenVertexArrays(1, &VertexArrayID);
    glBindVertexArray(VertexArrayID);

    // Create and compile our GLSL program from the shaders
    GLuint programID = LoadShaders( "VertShader.sl", "FragShader.sl" );

    // Get a handle for our "MVP" uniform
    GLuint MatrixID = glGetUniformLocation(programID, "MVP");
    GLuint RID = glGetUniformLocation(programID, "R");
    GLuint EyeID = glGetUniformLocation(programID, "eyePosition");
    GLuint TimeID = glGetUniformLocation(programID, "time");

    GLuint Texture = loadBMP_custom("r.bmp");
    GLuint TextID = glGetUniformLocation(programID, "mySampler");
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, Texture);

    // Projection matrix : 45? Field of View, display range : 0.1 unit <-> 100 units
    int fb_width, fb_height;
    glfwGetFramebufferSize(window, &fb_width, &fb_height);
    glm::mat4 Projection = glm::perspective(glm::radians(45.0f),
                    (float)fb_width / (float)fb_height, 0.1f, 100.0f);
    // Camera matrix : orbit around the origin at a fixed distance, so a mouse
    // drag only changes the two angles below.
    const float cam_dist = glm::length(glm::vec3(3.0f, 2.5f, 3.5f));
    const float home_yaw = std::atan2(3.0f, 3.5f);
    const float home_pitch = std::asin(2.5f / cam_dist);
    float cam_yaw = home_yaw;
    float cam_pitch = home_pitch;
    glm::vec3 camera(cam_dist * std::cos(cam_pitch) * std::sin(cam_yaw),
                     cam_dist * std::sin(cam_pitch),
                     cam_dist * std::cos(cam_pitch) * std::cos(cam_yaw));
    glm::mat4 View = glm::lookAt(
                    camera,
                    glm::vec3(0,0,0), // and looks at the origin
                    glm::vec3(0,1,0)  // Head is up
                           );
    // Model matrix : an identity matrix (model will be at the origin)
    glm::mat4 Model      = glm::mat4(1.0f);
    // Our ModelViewProjection : multiplication of our 3 matrices
    glm::mat4 MVP        = Projection * View * Model; // Remember, matrix multiplication is the other way around

    for (int i = 0; i < 26; ++i) {
        cube[i] = new OneCube(cubepos[i * 3] * 0.6,
                cubepos[i * 3 + 1] * 0.6, cubepos[i * 3 + 2] * 0.6);
        cube[i]->Init(RID);
    }

    Text* sign = new Text();
    sign->Init();

    glm::vec3 dir[] = {
        glm::vec3(0, 1, 0),
        glm::vec3(0, -1, 0),
        glm::vec3(-1, 0, 0),
        glm::vec3(1, 0, 0),
        glm::vec3(0, 0, 1),
        glm::vec3(0, 0, -1),
    };
    int control_keys[] = {
        GLFW_KEY_U, GLFW_KEY_D, GLFW_KEY_L, GLFW_KEY_R,
        GLFW_KEY_F, GLFW_KEY_B, GLFW_KEY_A, GLFW_KEY_W,
    };
    unsigned char key_idx[4][4] = {
        {4, 3, 5, 2},  // F, R, B, L
        {4, 1, 5, 0},  // F, D, B, U
        {2, 5, 3, 4},  // L, B, R, F
        {0, 5, 1, 4},  // U, B, D, F
    };

    // A turn in progress: which layer, which way, how far, and how fast.
    bool rotating = false;
    int step = 0;
    int ccw = 1;
    int quarter_turns = 1;
    float angle = 0.0f;
    float target = glm::radians(90.0f);
    float speed = turn_speed;
    auto start_turn = [&](int face, int direction, int quarters, float spd) {
        step = face;
        ccw = direction;
        quarter_turns = quarters;
        angle = 0.0f;
        target = glm::radians(90.0f * quarters);
        speed = spd;
        rotating = true;
    };

    /* The cube as the solver sees it: the colour drawn on every sticker. A
       cubie's place in the grid is where its own turns have carried it, not
       the slot its id was last put in, because rotating the whole cube moves
       every cubie without touching the ids. */
    unsigned char sticker[6][9];
    auto read_stickers = [&]() {
        for (int o = 0; o < 26; ++o) {
            const glm::mat4 &a = cube[o]->Angle();
            int pos[3];
            for (int k = 0; k < 3; ++k)
                pos[k] = (int)std::lround(a[0][k] * cubepos[o * 3] +
                                          a[1][k] * cubepos[o * 3 + 1] +
                                          a[2][k] * cubepos[o * 3 + 2]);
            for (int f = 0; f < 6; ++f) {
                int normal[3];
                const int k = StickerOnFace(f, pos, normal);
                if (k >= 0) sticker[f][k] = cube[o]->StickerToward(normal);
            }
        }
    };

    /* Which turn code index turns a face of the world: a whole cube rotation
       permutes dir with the keys but leaves the layers where they are, so while
       the key that plays a layer keeps meaning the same thing, the index does
       not. The solver names faces as they lie in the world. */
    auto turn_index = [&](int face) {
        int centre[3], normal[3];
        StickerSlot(face, 1, 1, centre, normal);
        for (int k = 0; k < 6; ++k)
            if (dir[k][0] == normal[0] && dir[k][1] == normal[1] &&
                dir[k][2] == normal[2])
                return k;
        return face;
    };

    /* Every face turn ever applied since the last scramble, as layer indices
       and quarter turns. hist_pos is how many of them are on the cube: moves
       before it can be undone, moves after it can be redone. A solution is
       appended after hist_pos and then played forward like a redo. */
    std::vector<FaceMove> history;
    size_t hist_pos = 0;
    bool auto_play = false;
    bool paused = false;
    bool solve_wanted = false;
    int pending_nav = 0;

    // A scramble is twenty turns of the layers, never the same layer twice in a
    // row, which is enough shuffling to look like a proper mess. It is applied
    // straight away rather than played back: the player asked for a mess, not
    // for the shuffling to be watched. It is the only thing that wipes history.
    srand((unsigned)time(NULL));
    auto scramble = [&](int turns) {
        history.clear();
        hist_pos = 0;
        auto_play = false;
        paused = false;
        pending_nav = 0;
        int last = -1;
        for (int i = 0; i < turns; ++i) {
            int face;
            do {
                face = rand() % 6;
            } while (face == last);
            last = face;
            // Counter clockwise is one step round, clockwise is three, which
            // is also how far the cubies themselves have to be turned.
            const int times = (rand() & 1) ? 1 : 3;
            const glm::mat4 rot = glm::rotate(glm::mat4(1.0f),
                    glm::radians(90.0f) * times, dir[face]);
            for (int j = 0; j < 9; ++j) {
                OneCube *c = cube[cubeidx[cubeface[face][j]]];
                c->AddAngle(rot);
                c->FitAngle();
            }
            for (int t = 0; t < times; ++t)
                rotate_cube(cubeidx, cubeface[face]);
        }
    };

    auto solve = [&]() {
        read_stickers();
        std::vector<FaceMove> plan;
        if (!SolveCube(sticker, plan)) {
            fprintf(stderr, "This position cannot be solved.\n");
            auto_play = false;
            return;
        }
        for (size_t i = 0; i < plan.size(); ++i)
            plan[i].face = (unsigned char)turn_index(plan[i].face);
        history.resize(hist_pos);
        history.insert(history.end(), plan.begin(), plan.end());
        auto_play = !plan.empty();
        paused = false;
        pending_nav = 0;
    };

    /* Whether the cube is together, and whether the player is owed a YOU WIN!
       for putting it back together: a cube that starts solved is not a win, but
       one that has just come back from a mess is. The window title repeats the
       sign where a screenshot still shows it. */
    bool cube_solved = true;
    bool won = false;
    auto check_solved = [&]() {
        read_stickers();
        const bool solved = StickersSolved(sticker);
        const bool was_won = won;
        if (solved && !cube_solved) won = true;
        if (!solved) won = false;
        cube_solved = solved;
        if (won != was_won)
            glfwSetWindowTitle(window, won ? "Rubik's Cube - You win!"
                                          : "Rubik's Cube");
    };

    // Add a slice of an in-flight turn to the cubies it moves.
    auto apply_turn = [&](float delta) {
        if (step > 5) { // Rotate the whole cube
            glm::mat4 r = glm::rotate(glm::mat4(1.0f),
                    delta * ccw, dir[step - 5]);
            for (int i = 0; i < 26; ++i)
                cube[i]->AddAngle(r);
        } else {
            glm::mat4 r = glm::rotate(glm::mat4(1.0f),
                    delta * ccw, dir[step]);
            for (int i = 0; i < 9; ++i)
                cube[cubeidx[cubeface[step][i]]]->AddAngle(r);
        }
    };

    // Land the turn in flight: snap the cubies, commit the layer to cubeidx
    // and, for a whole cube turn, carry the keys and axes round with it.
    auto finish_turn = [&]() {
        rotating = false;
        angle = 0;
        if (step > 5) { // Rotate the whole cube
            for (int i = 0; i < 26; ++i)
                cube[i]->FitAngle();
            // After rotation, Left becomes Back, ... , etc.
            int tmp = control_keys[key_idx[step - 5 + ccw][0]];
            for (int i = 0; i < 3; ++i)
                control_keys[key_idx[step - 5 + ccw][i]] =
                    control_keys[key_idx[step - 5 + ccw][i + 1]];
            control_keys[key_idx[step- 5 + ccw][3]] = tmp;
            glm::vec3 tmpdir = dir[key_idx[step - 5 + ccw][0]];
            for (int i = 0; i < 3; ++i)
                dir[key_idx[step - 5 + ccw][i]] =
                    dir[key_idx[step - 5 + ccw][i + 1]];
            dir[key_idx[step - 5 + ccw][3]] = tmpdir;
        } else {
            for (int i = 0; i < 9; ++i)
                cube[cubeidx[cubeface[step][i]]]->FitAngle();
            // Counter clockwise is one step round, clockwise is three.
            const int times = ((ccw > 0 ? 1 : 3) * quarter_turns) % 4;
            for (int i = 0; i < times; ++i)
                rotate_cube(cubeidx, cubeface[step]);
            check_solved();
        }
    };

    const char *save_path = "rubik.state";

    auto save_state = [&]() {
        std::ofstream out(save_path);
        if (!out) return;
        out << std::setprecision(9);
        out << "rubik save 1\n";
        out << "camera " << cam_yaw << ' ' << cam_pitch << '\n';
        out << "flags " << won << ' ' << cube_solved << ' '
            << auto_play << ' ' << paused << '\n';
        out << "cubeidx";
        for (int i = 0; i < 26; ++i) out << ' ' << (int)cubeidx[i];
        out << "\nangles\n";
        for (int i = 0; i < 26; ++i) {
            const glm::mat4 &a = cube[i]->Angle();
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c)
                    out << ' ' << (int)std::lround(a[r][c]);
            out << '\n';
        }
        out << "dir";
        for (int i = 0; i < 6; ++i)
            for (int k = 0; k < 3; ++k) out << ' ' << (int)dir[i][k];
        out << "\nkeys";
        for (int i = 0; i < 8; ++i) out << ' ' << control_keys[i];
        out << "\nhist " << hist_pos << ' ' << history.size() << '\n';
        for (size_t i = 0; i < history.size(); ++i)
            out << (int)history[i].face << ' '
                << (int)history[i].quarter << '\n';
    };

    auto load_state = [&]() -> bool {
        std::ifstream in(save_path);
        if (!in) return false;
        std::string magic, word;
        int version;
        if (!(in >> magic >> word >> version) || magic != "rubik" ||
            word != "save" || version != 1)
            return false;

        float yaw, pitch;
        if (!(in >> word) || word != "camera" || !(in >> yaw >> pitch))
            return false;

        int w, cs, ap, ps;
        if (!(in >> word) || word != "flags" ||
            !(in >> w >> cs >> ap >> ps))
            return false;

        unsigned char ci[26];
        if (!(in >> word) || word != "cubeidx") return false;
        for (int i = 0; i < 26; ++i) {
            int v;
            if (!(in >> v) || v < 0 || v > 25) return false;
            ci[i] = (unsigned char)v;
        }

        float ang[26][16];
        if (!(in >> word) || word != "angles") return false;
        for (int i = 0; i < 26; ++i)
            for (int k = 0; k < 16; ++k)
                if (!(in >> ang[i][k])) return false;

        float dr[6][3];
        if (!(in >> word) || word != "dir") return false;
        for (int i = 0; i < 6; ++i)
            for (int k = 0; k < 3; ++k)
                if (!(in >> dr[i][k])) return false;

        int keys[8];
        if (!(in >> word) || word != "keys") return false;
        for (int i = 0; i < 8; ++i)
            if (!(in >> keys[i])) return false;

        size_t hp, hn;
        if (!(in >> word) || word != "hist" || !(in >> hp >> hn))
            return false;
        std::vector<FaceMove> hist;
        for (size_t i = 0; i < hn; ++i) {
            int face, quarter;
            if (!(in >> face >> quarter) || face < 0 || face > 5 ||
                quarter < -2 || quarter > 2 || quarter == 0)
                return false;
            FaceMove m;
            m.face = (unsigned char)face;
            m.quarter = (signed char)quarter;
            hist.push_back(m);
        }
        if (hp > hist.size()) return false;

        // Everything read cleanly, so put it all back.
        cam_yaw = yaw;
        cam_pitch = pitch;
        camera = glm::vec3(
                cam_dist * std::cos(cam_pitch) * std::sin(cam_yaw),
                cam_dist * std::sin(cam_pitch),
                cam_dist * std::cos(cam_pitch) * std::cos(cam_yaw));
        View = glm::lookAt(camera, glm::vec3(0,0,0), glm::vec3(0,1,0));
        won = w != 0;
        cube_solved = cs != 0;
        auto_play = ap != 0;
        paused = ps != 0;
        for (int i = 0; i < 26; ++i)
            cubeidx[i] = ci[i];
        for (int i = 0; i < 26; ++i) {
            glm::mat4 m(1.0f);
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c)
                    m[r][c] = ang[i][r * 4 + c];
            cube[i]->SetAngle(m);
        }
        for (int i = 0; i < 6; ++i)
            dir[i] = glm::vec3(dr[i][0], dr[i][1], dr[i][2]);
        for (int i = 0; i < 8; ++i)
            control_keys[i] = keys[i];
        history = hist;
        hist_pos = hp;
        glfwSetWindowTitle(window, won ? "Rubik's Cube - You win!"
                                      : "Rubik's Cube");
        return true;
    };

    // Keys that do something once per press instead of for as long as held.
    const int watched[] = {GLFW_KEY_P, GLFW_KEY_S, GLFW_KEY_SPACE,
                           GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_O};
    bool held[sizeof(watched) / sizeof(watched[0])] = {false};
    auto just_pressed = [&](int key) {
        for (size_t i = 0; i < sizeof(watched) / sizeof(watched[0]); ++i) {
            if (watched[i] != key) continue;
            const bool down = glfwGetKey(window, key) == GLFW_PRESS;
            const bool fresh = down && !held[i];
            held[i] = down;
            return fresh;
        }
        return false;
    };

    load_state();

    // Use our shader
    glUseProgram(programID);

    glUniform1i(TextID, 0);
    glUniform3fv(EyeID, 1, &camera[0]);
    double last_time = glfwGetTime();
    bool dragging = false;
    double last_mx = 0, last_my = 0;
    do{
        // The sign at the end of the last frame left its own programme bound.
        glUseProgram(programID);

        // Keep the projection in sync with the window size
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width != fb_width || height != fb_height) {
            fb_width = width;
            fb_height = height;
            glViewport(0, 0, width, height);
            Projection = glm::perspective(glm::radians(45.0f),
                            (float)width / (float)height, 0.1f, 100.0f);
        }

        // Drag with the left mouse button to orbit the camera around the cube
        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) {
            if (dragging) {
                cam_yaw -= (float)(mx - last_mx) * 0.01f;
                cam_pitch -= (float)(my - last_my) * 0.01f;
                const float lim = glm::radians(89.0f);
                if (cam_pitch > lim) cam_pitch = lim;
                if (cam_pitch < -lim) cam_pitch = -lim;
                camera = glm::vec3(
                        cam_dist * std::cos(cam_pitch) * std::sin(cam_yaw),
                        cam_dist * std::sin(cam_pitch),
                        cam_dist * std::cos(cam_pitch) * std::cos(cam_yaw));
                View = glm::lookAt(camera, glm::vec3(0,0,0), glm::vec3(0,1,0));
                glUniform3fv(EyeID, 1, &camera[0]);
            }
            dragging = true;
        } else {
            dragging = false;
        }
        last_mx = mx;
        last_my = my;
        // Put the camera back where it started.
        if (just_pressed(GLFW_KEY_O)) {
            cam_yaw = home_yaw;
            cam_pitch = home_pitch;
            camera = glm::vec3(
                    cam_dist * std::cos(cam_pitch) * std::sin(cam_yaw),
                    cam_dist * std::sin(cam_pitch),
                    cam_dist * std::cos(cam_pitch) * std::cos(cam_yaw));
            View = glm::lookAt(camera, glm::vec3(0,0,0), glm::vec3(0,1,0));
            glUniform3fv(EyeID, 1, &camera[0]);
        }
        MVP = Projection * View * Model;
        glUniformMatrix4fv(MatrixID, 1, GL_FALSE, &MVP[0][0]);

        // Time based animation, clamped so a stall doesn't skip a whole turn
        double now = glfwGetTime();
        float dt = (float)(now - last_time);
        last_time = now;
        if (dt > 0.1f) dt = 0.1f;
        glUniform1f(TimeID, (float)now);

        // Clear the screen
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Keys that start something: a scramble, a solution, a pause, or one
        // step through history in either direction. A step pressed during a
        // turn is remembered and taken as soon as that turn lands.
        if (just_pressed(GLFW_KEY_P) && !rotating) {
            scramble(20);
            check_solved();
        }
        if (just_pressed(GLFW_KEY_S)) solve_wanted = true;
        if (just_pressed(GLFW_KEY_SPACE) && auto_play) paused = !paused;
        if (just_pressed(GLFW_KEY_RIGHT) && hist_pos < history.size()) {
            paused = true;
            pending_nav = 1;
        }
        if (just_pressed(GLFW_KEY_LEFT) && hist_pos > 0) {
            paused = true;
            pending_nav = -1;
        }

        if (rotating) {
            if (angle < target) {
                float delta = turn_step(angle, target, speed, dt);
                angle += delta;
                apply_turn(delta);
            } else {
                finish_turn();
            }
        } else if (solve_wanted) {
            // Solving waits for the turn in flight, so what is solved is what
            // the player sees.
            solve_wanted = false;
            solve();
        } else if (pending_nav != 0) {
            // Step one turn back or forward through history.
            if (pending_nav < 0 && hist_pos > 0) {
                FaceMove m = history[--hist_pos];
                m.quarter = -m.quarter;
                start_turn(m.face, move_way(m), move_quarters(m), plan_speed);
            } else if (pending_nav > 0 && hist_pos < history.size()) {
                const FaceMove &m = history[hist_pos++];
                start_turn(m.face, move_way(m), move_quarters(m), plan_speed);
            }
            pending_nav = 0;
        } else {
            int turn = -1;
            for (int i = 0; i < 8; ++i)
                if (glfwGetKey( window, control_keys[i]) == GLFW_PRESS){
                    turn = i;
                    break;
                }
            if (turn >= 0) {
                // Turning the cube or a face by hand takes over from the
                // automatic playback, but leaves the history intact.
                auto_play = false;
                const int direction =
                    glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ? -1 : 1;
                if (turn <= 5) {
                    // A new turn starts a new branch: anything undone is gone.
                    history.resize(hist_pos);
                    FaceMove m;
                    m.face = (unsigned char)turn;
                    m.quarter = (signed char)direction;
                    history.push_back(m);
                    ++hist_pos;
                }
                start_turn(turn, direction, 1, turn_speed);
            } else if (auto_play) {
                if (paused) {
                    // nothing until the player asks for it
                } else if (hist_pos < history.size()) {
                    const FaceMove &m = history[hist_pos++];
                    start_turn(m.face, move_way(m), move_quarters(m), plan_speed);
                } else {
                    auto_play = false;
                }
            }
        }

        for (int i = 0; i < 26; ++i)
            cube[i]->Render();
        if (won)
            sign->Draw("YOU WIN!", width, height, height * 0.07f,
                       (float)height / 110.0f);
        // Swap buffers
        glfwSwapBuffers(window);
        glfwPollEvents();

    } // Check if the ESC key was pressed or the window was closed
    while( glfwGetKey(window, GLFW_KEY_ESCAPE ) != GLFW_PRESS &&
           glfwWindowShouldClose(window) == 0 );
    // Land a turn still in flight so the saved cube has no half turn in it,
    // then write the cube, the camera and the history for the next run.
    if (rotating) {
        apply_turn(target - angle);
        finish_turn();
    }
    save_state();
    for (int i = 0; i < 26; ++i)
        delete cube[i];
    delete sign;
    // Cleanup VBO and shader
    glDeleteProgram(programID);
    glDeleteVertexArrays(1, &VertexArrayID);
    glDeleteTextures(1, &Texture);

    // Close OpenGL window and terminate GLFW
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
