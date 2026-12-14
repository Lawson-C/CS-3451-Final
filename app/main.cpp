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
    std::vector<glm::vec4> triangleVerts;
    OpenGLScreenCover *screen_cover = nullptr;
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
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/ray_tracing.vert", "shaders/ray_tracing.frag", "rt");
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/basic.frag", "screen");
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/basic.frag", "basic");
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/pyramid.frag", "pyramid");
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/floor.frag", "floor");
        OpenGLShaderLibrary::Instance()->Add_Shader_From_File("shaders/basic.vert", "shaders/sand.frag", "sand");

        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/pyramid_bricks.png", "bricks_color");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/pyramid_normal.png", "bricks_normal");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/floor_color.png", "floor_color");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/floor_normal.png", "floor_normal");
        OpenGLTextureLibrary::Instance()->Add_Texture_From_File("tex/sand_color.jpg", "sand_color");

        opengl_window->Add_Light(Vector3f(0.0, 50.0, 0.0), Vector3f(1.0, 0.8, 0.5), Vector3f(1.0, 1.0, 1.0), Vector3f(1.0, 1.0, 1.0));
        opengl_window->Add_Light(Vector3f(-15, 15, -15), Vector3f(0.6, 0.5, 0.3), Vector3f(.1, .1, .1), Vector3f(0.1, 0.1, 0.1));
        opengl_window->Add_Light(Vector3f(15, 15, -15), Vector3f(0.6, 0.5, 0.3), Vector3f(.1, .1, .1), Vector3f(0.1, 0.1, 0.1));
        opengl_window->Add_Light(Vector3f(-15, 15, 15), Vector3f(0.6, 0.5, 0.3), Vector3f(.1, .1, .1), Vector3f(0.1, 0.1, 0.1));
        opengl_window->Add_Light(Vector3f(15, 15, 15), Vector3f(0.6, 0.5, 0.3), Vector3f(.1, .1, .1), Vector3f(0.1, 0.1, 0.1));

        screen_cover = Add_Interactive_Object<OpenGLScreenCover>();
        Set_Polygon_Mode(screen_cover, PolygonMode::Fill);
        Uniform_Update();

        {
            //// create object by reading an obj mesh
            glm::mat4 t = glm::mat4(
                1, 0, 0, 0,
                0, 1, 0, 0,
                0, 0, 1, 0,
                0, 0, 0, 1);
            auto pyramid = Add_Obj_Mesh_Object("obj/pyramid.obj", t, 1);

            //// set object's material
            pyramid->Set_Ka(Vector3f(0.1, 0.1, 0.1));
            pyramid->Set_Kd(Vector3f(1, 1, 1));
            pyramid->Set_Ks(Vector3f(.01, .01, .01));
            pyramid->Set_Shininess(0);

            //// bind texture to object
            screen_cover->Add_Texture("pyramid_color", OpenGLTextureLibrary::Get_Texture("bricks_color"));
            screen_cover->Add_Texture("pyramid_normal", OpenGLTextureLibrary::Get_Texture("bricks_normal"));
        }

        {
            //// create object by reading an obj mesh
            glm::mat4 t = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -9.75f, 0.0f));
            auto floor = Add_Obj_Mesh_Object("obj/floor.obj", t, 3);

            //// set object's material
            floor->Set_Ka(Vector3f(0.1, 0.1, 0.1));
            floor->Set_Kd(Vector3f(1, 1, 1));
            floor->Set_Ks(Vector3f(.01, .01, .01));
            floor->Set_Shininess(255);

            //// bind texture to object
            screen_cover->Add_Texture("floor_color", OpenGLTextureLibrary::Get_Texture("floor_color"));
            screen_cover->Add_Texture("floor_normal", OpenGLTextureLibrary::Get_Texture("floor_normal"));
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

            glm::mat4 t = glm::mat4(
                1, 0, 0, 0,
                0, 1, 0, 0,
                0, 0, 1, 0,
                0, 0, 0, 1);
            auto obj = Add_Tri_Mesh_Object(vertices, elements, t, 4);

            //// set object's material
            obj->Set_Ka(Vector3f(1));
            obj->Set_Kd(Vector3f(1));
            obj->Set_Ks(Vector3f(0));
            obj->Set_Shininess(0);

            screen_cover->Add_Texture("sand_color", OpenGLTextureLibrary::Get_Texture("sand_color"));
        }

        screen_cover->use_tex = true;
        screen_cover->Set_Data_Refreshed();
        screen_cover->Initialize();
        screen_cover->Add_Shader_Program(OpenGLShaderLibrary::Get_Shader("rt"));
        screen_cover->Set_Triangle_Vertices(triangleVerts);

        Toggle_Play();
    }

    //// Update the uniformed variables used in shader
    void Uniform_Update()
    {
        screen_cover->setResolution((float)Win_Width(), (float)Win_Height());
        screen_cover->setTime(GLfloat(clock() - startTime) / CLOCKS_PER_SEC);
        screen_cover->setFrame(frame++);
    }

    //// add mesh object by reading an .obj file
    OpenGLTriangleMesh *Add_Obj_Mesh_Object(std::string obj_file_name, glm::mat4 t, int txID)
    {
        auto mesh_obj = Add_Interactive_Object<OpenGLTriangleMesh>();
        Array<std::shared_ptr<TriangleMesh<3>>> meshes;
        // Obj::Read_From_Obj_File(obj_file_name, meshes);
        Obj::Read_From_Obj_File_Discrete_Triangles(obj_file_name, meshes);

        mesh_obj->mesh = *meshes[0];
        mesh_obj->visible = false;
        std::cout << "load tri_mesh from obj file, #vtx: " << mesh_obj->mesh.Vertices().size() << ", #ele: " << mesh_obj->mesh.Elements().size() << std::endl;

        for (const auto &face : mesh_obj->mesh.Elements())
        {
            for (int corner = 0; corner < 3; ++corner)
            {
                const auto &v = mesh_obj->mesh.Vertices()[face[corner]];
                glm::vec4 worldPos = t * glm::vec4(
                    static_cast<float>(v[0]),
                    static_cast<float>(v[1]),
                    static_cast<float>(v[2]),
                    1.0f);
                worldPos.w = static_cast<float>(txID);
                triangleVerts.emplace_back(worldPos);
            }
        }

        mesh_object_array.push_back(mesh_obj);
        return mesh_obj;
    }

    //// add mesh object by reading an array of vertices and an array of elements
    OpenGLTriangleMesh *Add_Tri_Mesh_Object(const std::vector<Vector3> &vertices, const std::vector<Vector3i> &elements, glm::mat4 t, int txID)
    {
        auto obj = Add_Interactive_Object<OpenGLTriangleMesh>();
        obj->visible = false;
        mesh_object_array.push_back(obj);
        // set up vertices and elements
        obj->mesh.Vertices() = vertices;
        obj->mesh.Elements() = elements;

        for (const auto &face : elements)
        {
            for (int corner = 0; corner < 3; ++corner)
            {
                const auto &v = vertices[face[corner]];
                glm::vec4 worldPos = t * glm::vec4(
                    static_cast<float>(v[0]),
                    static_cast<float>(v[1]),
                    static_cast<float>(v[2]),
                    1.0f);
                worldPos.w = static_cast<float>(txID);
                triangleVerts.emplace_back(worldPos);
            }
        }

        return obj;
    }

    //// Go to next frame
    virtual void Toggle_Next_Frame()
    {
        Uniform_Update();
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