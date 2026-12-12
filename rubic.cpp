// Include standard headers
#include <stdio.h>
#include <stdlib.h>

// Include GLEW
#include <GL/glew.h>

// Include GLFW
#include <GLFW/glfw3.h>
GLFWwindow* window;

// Include GLM
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
using namespace glm;

#include "onecube.hpp"
#include "shader.hpp"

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

// Angle to turn this frame, never more than what is left of the quarter turn,
// so a turn always lands exactly on 90 degrees regardless of the frame rate.
float turn_step(float angle, float speed, float dt)
{
    float remaining = glm::radians(90.0f) - angle;
    float step = speed * dt;
    return step < remaining ? step : remaining;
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
    // Camera matrix
    glm::vec3 camera(3, 2.5, 3.5); // Camera position, in World Space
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
    GLfloat angle = 0;
    int step = 0;
    glm::vec3 dir[] = {
        glm::vec3(0, 1, 0),
        glm::vec3(0, -1, 0),
        glm::vec3(-1, 0, 0),
        glm::vec3(1, 0, 0),
        glm::vec3(0, 0, 1),
        glm::vec3(0, 0, -1),
    };
    bool rotating = false;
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
    char ccw = 1;

    // Use our shader
    glUseProgram(programID);

    glUniform1i(TextID, 0);
    glUniformMatrix4fv(MatrixID, 1, GL_FALSE, &MVP[0][0]);
    glUniform3fv(EyeID, 1, &camera[0]);
    double last_time = glfwGetTime();
    do{
        // Keep the projection in sync with the window size
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width != fb_width || height != fb_height) {
            fb_width = width;
            fb_height = height;
            glViewport(0, 0, width, height);
            Projection = glm::perspective(glm::radians(45.0f),
                            (float)width / (float)height, 0.1f, 100.0f);
            MVP = Projection * View * Model;
            glUniformMatrix4fv(MatrixID, 1, GL_FALSE, &MVP[0][0]);
        }

        // Time based animation, clamped so a stall doesn't skip a whole turn
        double now = glfwGetTime();
        float dt = (float)(now - last_time);
        last_time = now;
        if (dt > 0.1f) dt = 0.1f;
        glUniform1f(TimeID, (float)now);

        // Clear the screen
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if (rotating) {
            if (step > 5) { // Rotate the whole cube
                if (angle < glm::radians(90.0f)) {
                    float delta = turn_step(angle, turn_speed, dt);
                    angle += delta;
                    glm::mat4 rotate_speed = glm::rotate(glm::mat4(1.0f),
                        delta * ccw, dir[step - 5]);
                    for (int i = 0; i < 26; ++i)
                        cube[i]->AddAngle(rotate_speed);
                } else {
                    rotating = false;
                    angle = 0;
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
                }
            } else {  // if (step > 5)
                if (angle < glm::radians(90.0f)) {
                    float delta = turn_step(angle, turn_speed, dt);
                    angle += delta;
                    glm::mat4 rotate_speed = glm::rotate(glm::mat4(1.0f),
                            delta * ccw, dir[step]);
                    for (int i = 0; i < 9; ++i)
                        cube[cubeidx[cubeface[step][i]]]->AddAngle(rotate_speed);
                } else {
                    rotating = false;
                    angle = 0;
                    for (int i = 0; i < 9; ++i)
                        cube[cubeidx[cubeface[step][i]]]->FitAngle();
                    rotate_cube(cubeidx, cubeface[step]);
                    if (ccw == -1) {
                        rotate_cube(cubeidx, cubeface[step]);
                        rotate_cube(cubeidx, cubeface[step]);
                    }
                }
            }
        } else {
            for (int i = 0; i < 8; ++i)
                if (glfwGetKey( window, control_keys[i]) == GLFW_PRESS){
                    step = i;
                    rotating = true;
                    ccw = 1;  // Counter Clock Wise
                    break;
                }
            if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) {
                ccw = -1;   // Clock Wise
            }
        }

        for (int i = 0; i < 26; ++i)
            cube[i]->Render();
        // Swap buffers
        glfwSwapBuffers(window);
        glfwPollEvents();

    } // Check if the ESC key was pressed or the window was closed
    while( glfwGetKey(window, GLFW_KEY_ESCAPE ) != GLFW_PRESS &&
           glfwWindowShouldClose(window) == 0 );
    for (int i = 0; i < 26; ++i)
        delete cube[i];
    // Cleanup VBO and shader
    glDeleteProgram(programID);
    glDeleteVertexArrays(1, &VertexArrayID);
    glDeleteTextures(1, &Texture);

    // Close OpenGL window and terminate GLFW
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}

