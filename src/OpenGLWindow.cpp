// #####################################################################
//  OpenGL Window
//  Copyright (c) (2018-), Bo Zhu
// #####################################################################
#include "OpenGLWindow.h"
#include <iostream>

#ifdef __APPLE__
#include <OpenGL/gl.h>
#include <OpenGL/glu.h>
#include <GLUT/glut.h>
#else
#include <GL/freeglut.h>
#endif

#include "glm.hpp"
#include "gtc/matrix_transform.hpp"
#include "gtc/type_ptr.hpp"
#ifdef USE_STB
#include "StbImage.h"
#endif
#include "File.h"
#include "OpenGLObject.h"
#include "OpenGLBufferObjects.h"
#include "OpenGLViewer.h"

using namespace OpenGLUbos;
using namespace OpenGLFbos;

OpenGLWindow *OpenGLWindow::instance = nullptr;
const unsigned int time_per_frame = 20;

//////////////////////////////////////////////////////////////////////////
////OpenGLArcball
// The Arcball code is part of PhysBAM, written by Michael Lentine in 2008.
// The code distribution is governed by the license contained in the accompanying file PHYSBAM_COPYRIGHT.txt.
//////////////////////////////////////////////////////////////////////////
using Transform2f = Eigen::Transform<float, 2, Eigen::Affine>;
using Transform3f = Eigen::Transform<float, 3, Eigen::Affine>;
using Quaternionf = Eigen::Quaternionf;
using Quaterniond = Eigen::Quaterniond;

////////////////////////////////////////////////////////////////////////////////////////////////////
////OpenGLWindow
OpenGLWindow::OpenGLWindow()
{
    instance = this;
}

void OpenGLWindow::Init()
{
    Initialize_Window();
    Initialize_OpenGL();
}

void OpenGLWindow::Run()
{
    glutMainLoop();
}

void OpenGLWindow::Initialize_Window()
{
    int argc = 1;
    char *argv[1];
    argv[0] = (char *)(window_title.c_str());

    glutInit(&argc, argv);

#ifdef __APPLE__
    glutInitDisplayMode(GLUT_3_2_CORE_PROFILE | GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH | GLUT_ALPHA);
#else
    glutInitContextVersion(4, 2);
    glutInitContextFlags(GLUT_DEBUG);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutSetOption(GLUT_MULTISAMPLE, 8);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH | GLUT_ALPHA);
#endif

    glutInitWindowSize(win_w, win_h);
    window_id = glutCreateWindow(window_title.c_str());

    glutSetWindow(window_id);
    glutIdleFunc(Idle_Func_Glut);
    glutTimerFunc(time_per_frame, Timer_Func_Glut, 1);
    glutDisplayFunc(Display_Func_Glut);
    glutReshapeFunc(Reshape_Func_Glut);
    glutMouseFunc(Mouse_Func_Glut);
    glutMotionFunc(Motion_Func_Glut);
    glutKeyboardFunc(Keyboard_Func_Glut);
    glutKeyboardUpFunc(Keyboard_Up_Func_Glut);
    glutSpecialFunc(Keyboard_Special_Func_Glut);
    glutSpecialUpFunc(Keyboard_Special_Up_Func_Glut);
}

void OpenGLWindow::Initialize_OpenGL()
{
    if (!gladLoadGL())
    {
        std::cerr << "Error: [OpenGLWindow] Cannot initialize glad" << std::endl;
        return;
    }

    std::cout << "Opengl major version: " << GLVersion.major << ", minor version: " << GLVersion.minor << std::endl;

    glEnable(GL_DEPTH_TEST);
    glFrontFace(GL_CCW);

    glEnable(GL_MULTISAMPLE);
    glHint(GL_MULTISAMPLE_FILTER_HINT_NV, GL_NICEST);

    Initialize_Camera();
    Initialize_Ubos();
}

////////////////////////////////////////////////////////////////////////////////////////////////////
void OpenGLWindow::Display()
{
    auto report_gl_errors = [](const std::string& stage) {
        GLenum error;
        while ((error = glGetError()) != GL_NO_ERROR)
        {
            std::cerr << "Error: [OpenGLWindow] " << stage << ": "
                      << (const char *)gluErrorString(error) << std::endl;
        }
    };

    report_gl_errors("before frame");
    OpenGLShaderLibrary::Instance()->Update_Shaders();
    report_gl_errors("Update_Shaders");
    Update_Camera();
    report_gl_errors("Update_Camera");
    Preprocess();
    report_gl_errors("Preprocess");
    Clear_Buffers();
    report_gl_errors("Clear_Buffers");
    for (auto &obj : object_list)
    {
        obj->Display();
        report_gl_errors("Display " + obj->name);
    }

    Display_Text();
    report_gl_errors("Display_Text");
    if (display_offscreen)
    {
        Display_Offscreen();
        report_gl_errors("Display_Offscreen");
    }

}

void OpenGLWindow::Preprocess()
{
    bool use_preprocess = false;
    for (auto &obj : object_list)
    {
        OpenGLObject *o = dynamic_cast<OpenGLObject *>(obj.get());
        if (o->use_preprocess)
        {
            use_preprocess = true;
            break;
        }
    }
    if (!use_preprocess)
        return;

    bool use_depth_fbo = false;
    for (auto &obj : object_list)
    {
        OpenGLObject *o = dynamic_cast<OpenGLObject *>(obj.get());
        if (o->use_depth_fbo)
        {
            use_depth_fbo = true;
            break;
        }
    }
    if (use_depth_fbo)
    {
        GLuint depth_w = 1024, depth_h = 1024;
        auto fbo = Get_Depth_Fbo("depth");
        fbo->Resize(depth_w, depth_h);
        fbo->Clear();
    }

    for (auto &obj : object_list)
    {
        OpenGLObject *o = dynamic_cast<OpenGLObject *>(obj.get());
        if (!o->use_preprocess)
            continue;
        o->Preprocess();
    }
}

void OpenGLWindow::Update_Data_To_Render()
{
    for (auto &obj : object_list)
    {
        obj->Update_Data_To_Render();
    }
}

void OpenGLWindow::Redisplay()
{
    glutPostRedisplay();
}

void OpenGLWindow::Display_Offscreen()
{
#ifndef USE_STB
    std::cerr << "Error: stb is required for image io" << std::endl;
#else
    ////render to image
    if ((!display_offscreen_interactive && frame_offscreen != frame_offscreen_rendered) || display_offscreen_interactive)
    {
        int w = win_w;
        int h = win_h;
        int num_pixel = w * h;
        int num_comp = 3;
        GLubyte *pixels = new GLubyte[num_comp * num_pixel];
        GLubyte *pixels_flipped_y = new GLubyte[num_comp * num_pixel];
        glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels);
        for (int i = 0; i < h; i++)
        {
            int offset = w * num_comp * (h - i - 1);
            std::memcpy(pixels_flipped_y + offset, pixels + w * num_comp * i, w * num_comp);
        }
        int wrt_frame = display_offscreen_interactive ? frame_offscreen_rendered++ : frame_offscreen;
        if (!File::Directory_Exists(offscreen_output_dir.c_str()))
            File::Create_Directory(offscreen_output_dir);
        std::stringstream ss;
        ss << offscreen_output_dir << "/" << std::setfill('0') << std::setw(4) << wrt_frame << ".png";
        std::cout << "Offscreen render to image " << ss.str() << std::endl;
        int rst = Stb::Write_Png(ss.str().c_str(), w, h, num_comp, pixels_flipped_y, 0);
        delete pixels;
        delete pixels_flipped_y;
        if (!display_offscreen_interactive)
            frame_offscreen_rendered = frame_offscreen;
    }
#endif
}

void OpenGLWindow::Display_Text()
{
    if (texts.empty())
        return;

    // Text rendering uses features that are not available on MacOSX
    // Disable it.
#ifdef __APPLE__
    return;
#endif

    auto camera = Get_Camera_Ubo();
    glm::mat4 &ortho = camera->object.ortho;

    /*glPushAttrib(GL_ENABLE_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadMatrixf(glm::value_ptr(ortho));
    glColor3f(.5f,.5f,.5f);

    Vector2f step={10.f,15.f};
    int i=0;for(auto iter:texts){const std::string& text=iter.second;
        for(auto j=0;j<text.size();j++){
            Vector2f pos=Vector2f(step[0]*(float)j,(float)win_h-step[1]*((float)(i)+1.f));
            glRasterPos2f(pos[0],pos[1]);
            glutBitmapCharacter(GLUT_BITMAP_9_BY_15,text[j]);}i++;}

    glPopAttrib();
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();*/
}

////////////////////////////////////////////////////////////////////////////////////////////////////
void OpenGLWindow::Add_Object(OpenGLObject *object)
{
    object_list.push_back(std::unique_ptr<OpenGLObject>(object));
}

void OpenGLWindow::Add_Object(std::unique_ptr<OpenGLObject> &object)
{
    object_list.push_back(std::move(object));
}

void OpenGLWindow::Clear_Objects()
{
    object_list.clear();
}

////////////////////////////////////////////////////////////////////////////////////////////////////
void OpenGLWindow::Initialize_Camera()
{
    fp_camera.eye = glm::vec3(0, 2, 150);
    fp_camera.forward = glm::vec3(0, 0, -1);
    fp_camera.upward = glm::vec3(0, 1, 0);
    fp_camera.dir = -1.f;
    fp_camera.nearClip = 0.1f;
    fp_camera.farClip = 2000.f;
    fp_camera.speed = 0.125f;
    Update_Clip_Planes();
}

void OpenGLWindow::Update_Camera()
{
    if (fp_camera.dir >= 0.f)
    {
        float angle = atan2(-fp_camera.forward.z, -fp_camera.forward.x);
        fp_camera.eye += glm::vec3(
            -cos(angle + radians(fp_camera.dir)) * fp_camera.speed,
            0.f,
            -sin(angle + radians(fp_camera.dir)) * fp_camera.speed);
    }

    auto camera = Get_Camera_Ubo();

    glm::mat4 &proj = camera->object.projection;
    proj = glm::perspective(
        glm::radians(fovy),
        static_cast<float>(win_w) / static_cast<float>(win_h),
        fp_camera.nearClip,
        fp_camera.farClip);

    glm::mat4 &view = camera->object.view;
    view = glm::lookAt(fp_camera.eye, fp_camera.eye + fp_camera.forward * fp_camera.nearClip, fp_camera.upward);

    glm::mat4 &pvm = camera->object.pvm;
    pvm = proj * view; // assuming model matrix is identity

    glm::mat4 &ortho = camera->object.ortho;
    ortho = glm::ortho(0.f, static_cast<GLfloat>(win_w), 0.f, static_cast<GLfloat>(win_h));

    glm::vec4 &position = camera->object.position;
    position = glm::vec4(fp_camera.eye, 1.f);

    camera->Set_Block_Attributes();
}

void OpenGLWindow::Camera_Forward()
{
    if (fp_camera.dir == 0 && fp_camera.dir <= 45 || fp_camera.dir >= 315)
    {
        return;
    }
    else if (fp_camera.dir == 180 || fp_camera.dir == -1)
    {
        fp_camera.dir = 0;
    }
    else
    {
        fp_camera.dir = fp_camera.dir == 90 ? 45 : 315;
    }
}

void OpenGLWindow::Camera_Back()
{
    if (fp_camera.dir >= 135 && fp_camera.dir <= 225)
    {
        return;
    }
    else if (fp_camera.dir <= 0)
    {
        fp_camera.dir = 180;
    }
    else
    {
        fp_camera.dir = fp_camera.dir == 90 ? 135 : 225;
    }
}

void OpenGLWindow::Camera_Left()
{
    if (fp_camera.dir >= 225 && fp_camera.dir <= 315)
    {
        return;
    }
    else if (fp_camera.dir == 90 || fp_camera.dir == -1)
    {
        fp_camera.dir = 270;
    }
    else
    {
        fp_camera.dir = fp_camera.dir == 0 ? 315 : 225;
    }
}

void OpenGLWindow::Camera_Right()
{
    if (fp_camera.dir >= 45 && fp_camera.dir <= 135)
    {
        return;
    }
    else if (fp_camera.dir == 270 || fp_camera.dir == -1)
    {
        fp_camera.dir = 90;
    }
    else
    {
        fp_camera.dir = fp_camera.dir == 0 ? 45 : 135;
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////

void OpenGLWindow::Add_Portal(const Vector4f &pos, const Vector4f &size, const Vector4f &n)
{
    auto p = Add_Port(glm::vec4(pos[0], pos[1], pos[2], pos[3]), glm::vec4(size[0], size[1], size[2], size[3]), glm::vec4(n[0], n[1], n[2], n[3]));
    if (p == nullptr)
    {
        std::cerr << "Error: [OpenGLWindow] could not add portal" << std::endl;
        return;
    }
    Update_Portals_Ubo();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

void OpenGLWindow::Add_Material(int txID, const Vector3f &ka, const Vector3f &kd, const Vector3f &ks, const float shininess)
{
    auto m = Add_Mat(txID, glm::vec3(ka[0], ka[1], ka[2]), glm::vec3(kd[0], kd[1], kd[2]), glm::vec3(ks[0], ks[1], ks[2]), shininess);
    if (m == nullptr)
    {
        std::cerr << "Error: [OpenGLWindow] could not add material" << std::endl;
        return;
    }
    Update_Mats_Ubo();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

void OpenGLWindow::Add_Light(const Vector3f &pos, const Vector3f &Ia, const Vector3f &Id, const Vector3f &Is)
{
    auto light = Add_Point_Light(glm::vec3(pos[0], pos[1], pos[2]));
    if (light == nullptr)
    {
        std::cerr << "Error: [OpenGLWindow] could not add light" << std::endl;
        return;
    }
    light->amb = glm::vec4(Ia[0], Ia[1], Ia[2], 1.f);
    light->dif = glm::vec4(Id[0], Id[1], Id[2], 1.f);
    light->spec = glm::vec4(Is[0], Is[1], Is[2], 1.f);
    Update_Lights_Ubo();
}

////////////////////////////////////////////////////////////////////////////////////////////////////
void OpenGLWindow::Idle_Func_Glut()
{
    instance->Idle_Func();
    glutPostRedisplay();
}

void OpenGLWindow::Timer_Func_Glut(int value)
{
    instance->Timer_Func();
    glutTimerFunc(time_per_frame, Timer_Func_Glut, 1);
}

void OpenGLWindow::Display_Func_Glut()
{
    instance->Display();
    glutSwapBuffers();
}

void OpenGLWindow::Reshape_Func_Glut(int w, int h)
{
    instance->Reshape_Func(w, h);
}

void OpenGLWindow::Mouse_Func_Glut(int button, int state, int x, int y)
{
    instance->Mouse_Func(button, state, x, y);
}

void OpenGLWindow::Motion_Func_Glut(int x, int y)
{
    instance->Motion_Func(x, y);
}

void OpenGLWindow::Keyboard_Func_Glut(unsigned char key, int x, int y)
{
    instance->Keyboard_Func(key, x, y);
}

void OpenGLWindow::Keyboard_Up_Func_Glut(unsigned char key, int x, int y)
{
    instance->Keyboard_Up_Func(key, x, y);
}

void OpenGLWindow::Keyboard_Special_Func_Glut(int key, int x, int y)
{
    instance->Keyboard_Special_Func(key, x, y);
}

void OpenGLWindow::Keyboard_Special_Up_Func_Glut(int key, int x, int y)
{
    instance->Keyboard_Special_Up_Func(key, x, y);
}

void OpenGLWindow::Idle_Func()
{
    if (idle_callback != nullptr)
    {
        (*idle_callback)();
    }
}

void OpenGLWindow::Timer_Func()
{
    if (timer_callback != nullptr)
    {
        (*timer_callback)();
    }
}

void OpenGLWindow::Reshape_Func(int w, int h)
{
    if (resizable)
    {
        win_w = w;
        win_h = h;
        glViewport(0, 0, (GLsizei)win_w, (GLsizei)win_h);
    }
    else
    {
        glutReshapeWindow(win_w, win_h);
    }
}

void OpenGLWindow::Mouse_Func(int button, int state, int x, int y)
{
    int bl_x = x;
    int bl_y = win_h - y;
    int left = (button == GLUT_LEFT_BUTTON ? 1 : 0) * (state == GLUT_DOWN ? 1 : -1);
    int right = (button == GLUT_RIGHT_BUTTON ? 1 : 0) * (state == GLUT_DOWN ? 1 : -1);
    int middle = (button == GLUT_MIDDLE_BUTTON ? 1 : 0) * (state == GLUT_DOWN ? 1 : -1);

    bool is_focus_captured = false;
    for (auto &obj : object_list)
    {
        is_focus_captured = obj->Mouse_Click(left, right, middle, bl_x, bl_y, Win_Width(), Win_Height());
        if (is_focus_captured)
        {
            mouse_x = x;
            mouse_y = y;
            Redisplay();
            return;
        }
    }

    if (opengl_viewer != nullptr)
    {
        is_focus_captured = opengl_viewer->Mouse_Click(left, right, middle, bl_x, bl_y, Win_Width(), Win_Height());
        if (is_focus_captured)
        {
            mouse_x = x;
            mouse_y = y;
            Redisplay();
            return;
        }
    }

    switch (button)
    {
    case GLUT_LEFT_BUTTON:
        if (use_2d_display)
            break;
        if (state == GLUT_DOWN)
        {
            mouse_state = MouseState::Rotation; // or MouseState::Look
        }
        else if (state == GLUT_UP && mouse_state == MouseState::Rotation)
        {
            mouse_state = MouseState::None;
        }
        break;
    case GLUT_RIGHT_BUTTON:
        if (state == GLUT_DOWN)
        {
            mouse_state = MouseState::Zoom; // e.g., FOV zoom or strafe/elevation
        }
        else if (state == GLUT_UP && mouse_state == MouseState::Zoom)
        {
            mouse_state = MouseState::None;
        }
        break;
    case GLUT_MIDDLE_BUTTON:
        if (state == GLUT_DOWN)
        {
            mouse_state = MouseState::Motion; // e.g., pan/move eye
        }
        else if (state == GLUT_UP && mouse_state == MouseState::Motion)
        {
            mouse_state = MouseState::None;
        }
        break;
    }

    mouse_x = x;
    mouse_y = y;
}

void OpenGLWindow::Motion_Func(int x, int y)
{
    int bl_x = x;
    int bl_y = win_h - y;
    bool is_focus_captured = false;
    for (auto &obj : object_list)
    {
        is_focus_captured = obj->Mouse_Drag(bl_x, bl_y, Win_Width(), Win_Height());
        if (is_focus_captured)
        {
            mouse_x = x;
            mouse_y = y;
            Redisplay();
            return;
        }
    }

    if (opengl_viewer != nullptr)
    {
        is_focus_captured = opengl_viewer->Mouse_Drag(bl_x, bl_y, Win_Width(), Win_Height());
        if (is_focus_captured)
        {
            mouse_x = x;
            mouse_y = y;
            Redisplay();
            return;
        }
    }

    float dx = static_cast<float>(x - mouse_x);
    float dy = static_cast<float>(y - mouse_y);

    switch (mouse_state)
    {
    case MouseState::Rotation:
    {
        const float sensitivity = 0.005f;
        float yaw = -dx * sensitivity;
        float pitch = -dy * sensitivity;

        const glm::vec3 world_up(0.0f, 1.0f, 0.0f);
        glm::vec3 f = glm::normalize(fp_camera.forward);

        // 1. Yaw around world up (keeps horizon level)
        glm::mat4 yaw_mat = glm::rotate(glm::mat4(1.0f), yaw, world_up);
        f = glm::normalize(glm::vec3(yaw_mat * glm::vec4(f, 0.0f)));

        // 2. Pitch around horizontal right vector (cross product with world_up)
        glm::vec3 right = glm::normalize(glm::cross(f, world_up));
        glm::mat4 pitch_mat = glm::rotate(glm::mat4(1.0f), pitch, right);
        glm::vec3 candidate_f = glm::normalize(glm::vec3(pitch_mat * glm::vec4(f, 0.0f)));

        // Prevent looking straight up/down past the pole where cross(f, world_up) degenerates
        if (std::abs(glm::dot(candidate_f, world_up)) < 0.995f)
        {
            f = candidate_f;
        }

        // 3. Recompute camera right and upward strictly orthogonal to f
        right = glm::normalize(glm::cross(f, world_up));
        glm::vec3 up = glm::normalize(glm::cross(right, f));

        fp_camera.forward = f;
        fp_camera.upward = up;
        break;
    }
    case MouseState::Zoom:
    {
        // Example: move eye forward/back along look direction (or adjust fovy)
        const float move_speed = 0.05f;
        fp_camera.eye += glm::normalize(fp_camera.forward) * (-dy * move_speed);
        break;
    }
    case MouseState::Motion:
    {
        // Example: strafe right and elevate/pan eye in camera space
        const float pan_speed = 0.02f;
        glm::vec3 f = glm::normalize(fp_camera.forward);
        glm::vec3 up = glm::normalize(fp_camera.upward);
        glm::vec3 right = glm::normalize(glm::cross(f, up));
        fp_camera.eye += right * (-dx * pan_speed) + up * (-dy * pan_speed);
        break;
    }
    default:
        break;
    }

    mouse_x = x;
    mouse_y = y;
    Update_Camera();
    Redisplay();
}

void OpenGLWindow::Keyboard_Func(unsigned char key, int x, int y)
{
    int bl_x = x;
    int bl_y = win_h - y;
    bool is_focus_captured = false;
    for (auto &obj : object_list)
    {
        is_focus_captured = obj->Keyboard(key, bl_x, bl_y, true);
        if (is_focus_captured)
            break;
    }
    if (is_focus_captured)
    {
        Redisplay();
        return;
    }

    ////Check if a keyboard callback is available
    auto c = keyboard_callbacks.find(std::string(1, key));
    if (c != keyboard_callbacks.end())
    {
        (*c->second)();
        Redisplay();
    }
}

void OpenGLWindow::Keyboard_Up_Func(unsigned char key, int x, int y)
{
    int bl_x = x;
    int bl_y = win_h - y;
    bool is_focus_captured = false;
    for (auto &obj : object_list)
    {
        is_focus_captured = obj->Keyboard(key, bl_x, bl_y, false);
        if (is_focus_captured)
            break;
    }
    if (is_focus_captured)
    {
        Redisplay();
        return;
    }

    switch (key)
    {
    case 'w':
        if (fp_camera.dir == 0)
        {
            fp_camera.dir = -1.f;
        }
        else if (fp_camera.dir >= 135 && fp_camera.dir <= 225)
        {
            return;
        }
        else
            fp_camera.dir = fp_camera.dir == 45 ? 90 : 270;
        break;
    case 's':
        if (fp_camera.dir == 180)
        {
            fp_camera.dir = -1.f;
        }
        else if (fp_camera.dir >= 315 || fp_camera.dir <= 45)
        {
            return;
        }
        else
        {
            fp_camera.dir = fp_camera.dir == 135 ? 90 : 270;
        }
        break;
    case 'a':
        if (fp_camera.dir == 270)
        {
            fp_camera.dir = -1.f;
        }
        else if (fp_camera.dir >= 45 && fp_camera.dir <= 135)
        {
            return;
        }
        else
        {
            fp_camera.dir = fp_camera.dir == 225 ? 180 : 0;
        }
        break;
    case 'd':
        if (fp_camera.dir == 90)
        {
            fp_camera.dir = -1.f;
        }
        else if (fp_camera.dir >= 225 && fp_camera.dir <= 315)
        {
            return;
        }
        else
        {
            fp_camera.dir = fp_camera.dir == 135 ? 180 : 0;
        }
        break;
    }
}

void OpenGLWindow::Keyboard_Special_Func(int key, int x, int y)
{
    int bl_x = x;
    int bl_y = win_h - y;
    bool is_focus_captured = false;
    for (auto &obj : object_list)
    {
        is_focus_captured = obj->Keyboard_Special(key, bl_x, bl_y, true);
        if (is_focus_captured)
            break;
    }
    if (is_focus_captured)
    {
        Redisplay();
        return;
    }
}

void OpenGLWindow::Keyboard_Special_Up_Func(int key, int x, int y)
{
    int bl_x = x;
    int bl_y = win_h - y;
    bool is_focus_captured = false;
    for (auto &obj : object_list)
    {
        is_focus_captured = obj->Keyboard_Special(key, bl_x, bl_y, false);
        if (is_focus_captured)
            break;
    }
    if (is_focus_captured)
    {
        Redisplay();
        return;
    }
}

void OpenGLWindow::Quit()
{
    exit(0);
}

void OpenGLWindow::Toggle_Offscreen()
{
    display_offscreen = !display_offscreen;
}

////////////////////////////////////////////////////////////////////////////////////////////////////
Vector3f OpenGLWindow::Project(const Vector3f &pos)
{
    auto camera = Get_Camera_Ubo();
    glm::mat4 mv = camera->object.view; ////assuming model matrix is identity
    glm::mat4 proj = camera->object.projection;
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glm::vec3 v(pos[0], pos[1], pos[2]);
    glm::vec4 vp;
    for (int i = 0; i < 4; i++)
        vp[i] = (GLfloat)viewport[i];
    glm::vec3 wpos = glm::project(v, mv, proj, vp);
    return Vector3f(wpos[0], wpos[1], wpos[2]);
}

Vector3f OpenGLWindow::Unproject(const Vector3f &win_pos)
{
    auto camera = Get_Camera_Ubo();
    glm::mat4 mv = camera->object.view; ////assuming model matrix is identity
    glm::mat4 proj = camera->object.projection;
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glm::vec4 vp;
    for (int i = 0; i < 4; i++)
        vp[i] = (GLfloat)viewport[i];
    glm::vec3 world = glm::unProject(glm::vec3(win_pos[0], win_pos[1], win_pos[2]), mv, proj, vp);
    return Vector3f(world[0], world[1], world[2]);
}

GLfloat OpenGLWindow::Win_Depth(int bl_win_x, int bl_win_y)
{
    GLfloat depth;
    glReadPixels(bl_win_x, bl_win_y, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);
    return depth;
}

Vector3f OpenGLWindow::Win_Coord_To_World_Coord(int bl_win_x, int bl_win_y)
{
    GLfloat depth = Win_Depth(bl_win_x, bl_win_y);
    Vector3f win_pos = Vector3f((float)bl_win_x, (float)bl_win_y, depth);
    Vector3f pos = Unproject(win_pos);
    return pos;
}

// PhysBAM Function: This function converts mouse space pixel coordinates to the normalize coordinates the arcball expects
Vector2f OpenGLWindow::Win_To_Norm_Coord(int x, int y)
{
    if (win_w >= win_h)
    {
        return Vector2f(((float)x / win_w - 0.5f) * 2.f * ((float)win_w / (float)win_h), -((float)y / (float)win_h - 0.5f) * 2.f);
    }
    else
    {
        return Vector2f(((float)x / (float)win_w - 0.5f) * 2.f, -((float)y / (float)win_h - 0.5f) * 2.f * (win_h / win_w));
    }
}

void OpenGLWindow::Clear_Buffers()
{
    glClearColor(.7f, .7f, .7f, 0.f); ////background color
    glClearDepth(1);
    glEnable(GL_DEPTH_TEST);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void OpenGLWindow::Update_Clip_Planes()
{
    fp_camera.nearClip = .1f;
    fp_camera.farClip = 1000.f;
}

void OpenGLWindow::Set_Keyboard_Callback(const std::string &key, std::function<void(void)> *callback)
{
    auto c = keyboard_callbacks.find(key);
    if (c == keyboard_callbacks.end())
    {
        keyboard_callbacks.insert(std::pair<std::string, std::function<void(void)> *>(key, callback));
    }
    else
    {
        keyboard_callbacks[key] = callback;
    }
}

void OpenGLWindow::Set_Idle_Callback(std::function<void(void)> *callback)
{
    idle_callback = callback;
}

void OpenGLWindow::Set_Timer_Callback(std::function<void(void)> *callback)
{
    timer_callback = callback;
}

GLuint Win_Width()
{
    if (OpenGLWindow::instance == nullptr)
        return -1;
    else
        return OpenGLWindow::instance->win_w;
}

GLuint Win_Height()
{
    if (OpenGLWindow::instance == nullptr)
        return -1;
    else
        return OpenGLWindow::instance->win_h;
}

void Disable_Resize_Window()
{
    if (OpenGLWindow::instance == nullptr)
        return;
    else
        OpenGLWindow::instance->resizable = false;
}
