#include "Common.h"
#include "OpenGLCommon.h"
#include "OpenGLMarkerObjects.h"
#include "OpenGLBgEffect.h"
#include "OpenGLMesh.h"
#include "OpenGLViewer.h"
#include "OpenGLWindow.h"
#include "TinyObjLoader.h"
#include "OpenGLSkybox.h"
#include <algorithm>
#include <iostream>
#include <random>
#include <unordered_set>
#include <vector>
#include <string>

#ifndef __Main_cpp__
#define __Main_cpp__

#ifdef __APPLE__
#define CLOCKS_PER_SEC 100000
#endif

class MyDriver : public OpenGLViewer
{
    std::vector<OpenGLTriangleMesh *> mesh_object_array;
    OpenGLBgEffect *bgEffect = nullptr;
    OpenGLSkybox *skybox = nullptr;
    clock_t startTime;

public:
    virtual void Initialize()
    {
        draw_axes = true;
        startTime = clock();
        OpenGLViewer::Initialize();
    }

    virtual void Initialize_Data()
    {
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/basic.frag", "basic");
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/environment.frag", "environment");
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/pyramid.frag", "pyramid");
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/floor.frag", "floor");
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/sand.frag", "sand");

        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/earth_color.png", "sphere_color");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/earth_normal.png", "sphere_normal");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/bunny_color.jpg", "bunny_color");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/bunny_normal.png", "bunny_normal");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/window.png", "window_color");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/buzz_color.png", "buzz_color");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/star.png", "star_color");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/pyramid_bricks.png", "bricks_color");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/pyramid_normal.png", "bricks_normal");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/floor_color.png", "floor_color");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/floor_normal.png", "floor_normal");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/sand_color.jpg", "sand_color");

        opengl_window->Add_Light(Vector3f(0.0, 1.0, 0.0), Vector3f(1.0, 0.8, 0.5), Vector3f(2.0, 2.0, 2.0), Vector3f(5.0, 5.0, 5.0));
        opengl_window->Add_Light(Vector3f(-15, 15, -15), Vector3f(0.6, 0.5, 0.3), Vector3f(.1, .1, .1), Vector3f(0.1, 0.1, 0.1));
        opengl_window->Add_Light(Vector3f(15, 15, -15), Vector3f(0.6, 0.5, 0.3), Vector3f(.1, .1, .1), Vector3f(0.1, 0.1, 0.1));
        opengl_window->Add_Light(Vector3f(-15, 15, 15), Vector3f(0.6, 0.5, 0.3), Vector3f(.1, .1, .1), Vector3f(0.1, 0.1, 0.1));
        opengl_window->Add_Light(Vector3f(15, 15, 15), Vector3f(0.6, 0.5, 0.3), Vector3f(.1, .1, .1), Vector3f(0.1, 0.1, 0.1));

        //// Background Option (4): Sky sphere
        //// Here we provide a default implementation of a textured sphere; customize it for your own sky sphere
        {
            //// create object by reading an obj mesh
            auto sphere = Add_Obj_Mesh_Object("obj/sphere.obj");

            //// set object's transform
            Matrix4f t;
            t << 1, 0, 0,-15,
                0, 1, 0, 15,
                0, 0, 1, -15,
                0, 0, 0, 1;
            sphere->Set_Model_Matrix(t);

            //// set object's material
            sphere->Set_Ka(Vector3f(0.5, 0.5, 1.0));
            sphere->Set_Kd(Vector3f(0.7, 0.7, 0.7));
            sphere->Set_Ks(Vector3f(2, 2, 2));
            sphere->Set_Shininess(128);

            //// bind texture to object
            sphere->Add_Texture("tex_color", OpenGLTextureLibrary::Get_Texture("sphere_color"));
            sphere->Add_Texture("tex_normal", OpenGLTextureLibrary::Get_Texture("sphere_normal"));

            //// bind shader to object
            sphere->Add_Shader_Program(OpenGLShaderLibrary::Get_Shader("basic"));
        }

        {
            //// create object by reading an obj mesh
            auto pyramid = Add_Obj_Mesh_Object("obj/pyramid.obj");

            //// set object's transform
            Matrix4f t;
            t << 1, 0, 0, 0,
                0, 1, 0, 0,
                0, 0, 1, 0,
                0, 0, 0, 1;
            pyramid->Set_Model_Matrix(t);

            //// set object's material
            pyramid->Set_Ka(Vector3f(0.1, 0.1, 0.1));
            pyramid->Set_Kd(Vector3f(1, 1, 1));
            pyramid->Set_Ks(Vector3f(.01, .01, .01));
            pyramid->Set_Shininess(0);

            //// bind texture to object
            pyramid->Add_Texture("tex_color", OpenGLTextureLibrary::Get_Texture("bricks_color"));
            pyramid->Add_Texture("tex_normal", OpenGLTextureLibrary::Get_Texture("bricks_normal"));

            //// bind shader to object
            pyramid->Add_Shader_Program(OpenGLShaderLibrary::Get_Shader("pyramid"));
        }

        {
            //// create object by reading an obj mesh
            auto floor = Add_Obj_Mesh_Object("obj/floor.obj");

            //// set object's transform
            Matrix4f t;
            t << 1, 0, 0, 0,
                0, 1, 0, -9.5,
                0, 0, 1, 0,
                0, 0, 0, 1;
            floor->Set_Model_Matrix(t);

            //// set object's material
            floor->Set_Ka(Vector3f(0.1, 0.1, 0.1));
            floor->Set_Kd(Vector3f(1, 1, 1));
            floor->Set_Ks(Vector3f(.01, .01, .01));
            floor->Set_Shininess(255);

            //// bind texture to object
            floor->Add_Texture("tex_color", OpenGLTextureLibrary::Get_Texture("floor_color"));
            floor->Add_Texture("tex_normal", OpenGLTextureLibrary::Get_Texture("floor_normal"));

            //// bind shader to object
            floor->Add_Shader_Program(OpenGLShaderLibrary::Get_Shader("floor"));
        }

        {
            std::vector<Vector3> vertices = {
                Vector3(-2000, 0, -2000),
                Vector3(2000, 0, -2000),
                Vector3(-2000, 0, -80),
                Vector3(2000, 0, -80),

                Vector3(-2000, 0, 80),
                Vector3(2000, 0, 80),
                Vector3(-2000, 0, 2000),
                Vector3(2000, 0, 2000),

                Vector3(-2000, 0, -80),
                Vector3(-80, 0, -80),
                Vector3(-2000, 0, 80),
                Vector3(-80, 0, 80),

                Vector3(80, 0, -80),
                Vector3(2000, 0, -80),
                Vector3(80, 0, 80),
                Vector3(2000, 0, 80)};
            std::vector<Vector3i> elements = {
                Vector3i(0, 2, 1),
                Vector3i(1, 2, 3),
            
                Vector3i(4, 6, 5),
                Vector3i(5, 6, 7),

                Vector3i(8, 10, 9),
                Vector3i(9, 10, 11),

                Vector3i(12, 14, 13),
                Vector3i(13, 14, 15)};
            auto obj = Add_Tri_Mesh_Object(vertices, elements);

            Matrix4f t;
            t << 1, 0, 0, 0,
                0, 1, 0, 0,
                0, 0, 1, 0,
                0, 0, 0, 1;

            obj->Set_Model_Matrix(t);

            obj->Add_Texture("tex_color", OpenGLTextureLibrary::Get_Texture("sand_color"));
            obj->Add_Shader_Program(OpenGLShaderLibrary::Get_Shader("sand"));
        }

        //// Here we show an example of shading (ray-tracing) a sphere with environment mapping
        /*
        {
            //// create object by reading an obj mesh
            auto sphere2 = Add_Obj_Mesh_Object("obj/sphere.obj");

            //// set object's transform
            Matrix4f t;
            t << .6, 0, 0, 0,
                0, .6, 0, -.5,
                0, 0, .6, 1,
                0, 0, 0, 1;
            sphere2->Set_Model_Matrix(t);

            //// bind shader to object
            sphere2->Add_Shader_Program(OpenGLShaderLibrary::Get_Shader("environment")); // bind shader to object
        }
        */

        //// This for-loop updates the rendering model for each object on the list
        for (auto &mesh_obj : mesh_object_array)
        {
            Set_Polygon_Mode(mesh_obj, PolygonMode::Fill);
            Set_Shading_Mode(mesh_obj, ShadingMode::TexAlpha);
            mesh_obj->Set_Data_Refreshed();
            mesh_obj->Initialize();
        }
        Toggle_Play();
    }

    //// add mesh object by reading an .obj file
    OpenGLTriangleMesh *Add_Obj_Mesh_Object(std::string obj_file_name)
    {
        auto mesh_obj = Add_Interactive_Object<OpenGLTriangleMesh>();
        Array<std::shared_ptr<TriangleMesh<3>>> meshes;
        // Obj::Read_From_Obj_File(obj_file_name, meshes);
        Obj::Read_From_Obj_File_Discrete_Triangles(obj_file_name, meshes);

        mesh_obj->mesh = *meshes[0];
        std::cout << "load tri_mesh from obj file, #vtx: " << mesh_obj->mesh.Vertices().size() << ", #ele: " << mesh_obj->mesh.Elements().size() << std::endl;

        mesh_object_array.push_back(mesh_obj);
        return mesh_obj;
    }

    //// add mesh object by reading an array of vertices and an array of elements
    OpenGLTriangleMesh *Add_Tri_Mesh_Object(const std::vector<Vector3> &vertices, const std::vector<Vector3i> &elements)
    {
        auto obj = Add_Interactive_Object<OpenGLTriangleMesh>();
        mesh_object_array.push_back(obj);
        // set up vertices and elements
        obj->mesh.Vertices() = vertices;
        obj->mesh.Elements() = elements;

        return obj;
    }

    //// Go to next frame
    virtual void Toggle_Next_Frame()
    {
        for (auto &mesh_obj : mesh_object_array)
            mesh_obj->setTime(GLfloat(clock() - startTime) / CLOCKS_PER_SEC);

        if (bgEffect)
        {
            bgEffect->setResolution((float)Win_Width(), (float)Win_Height());
            bgEffect->setTime(GLfloat(clock() - startTime) / CLOCKS_PER_SEC);
            bgEffect->setFrame(frame++);
        }

        if (skybox)
        {
            skybox->setTime(GLfloat(clock() - startTime) / CLOCKS_PER_SEC);
        }

        OpenGLViewer::Toggle_Next_Frame();
    }

    ////Keyboard interaction
    virtual void Initialize_Common_Callback_Keys()
    {
        OpenGLViewer::Initialize_Common_Callback_Keys();
        Bind_Callback_Key('w', &Keyboard_Event_W_Func, "Forward");
        Bind_Callback_Key('s', &Keyboard_Event_S_Func, "Backward");
        Bind_Callback_Key('d', &Keyboard_Event_D_Func, "Left");
        Bind_Callback_Key('a', &Keyboard_Event_A_Func, "Right");
    }

    virtual void Keyboard_Event_W()
    {
        opengl_window->Camera_Forward();
    }

    virtual void Keyboard_Event_S()
    {
        opengl_window->Camera_Back();
    }

    virtual void Keyboard_Event_A()
    {
        opengl_window->Camera_Left();
    }

    virtual void Keyboard_Event_D()
    {
        opengl_window->Camera_Right();
    }

    Define_Function_Object(MyDriver, Keyboard_Event_W);
    Define_Function_Object(MyDriver, Keyboard_Event_A);
    Define_Function_Object(MyDriver, Keyboard_Event_S);
    Define_Function_Object(MyDriver, Keyboard_Event_D);

    virtual void Run()
    {
        OpenGLViewer::Run();
    }
};

int main(int argc, char *argv[])
{
    MyDriver driver;
    driver.Initialize();
    driver.Run();
}

#endif