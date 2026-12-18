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
    std::vector<glm::vec4> tangentVecs;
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

            opengl_window->Add_Light(Vector3f(0.0, 15.0, 0.0),
                                     Vector3f(1.0, 0.8, 0.5),
                                     Vector3f(.25, .25, .25),
                                     Vector3f(1.0, 1.0, 1.0));
            Vector3f kA = Vector3f(.03, .025, .015);
            Vector3f kD = Vector3f(1, 1, 1);
            Vector3f kS = Vector3f(.01, .01, .01);
            // opengl_window->Add_Light(Vector3f(-30, 30, -30), kA, kD, kS);
            // opengl_window->Add_Light(Vector3f(30, 30, -30), kA, kD, kS);
            // opengl_window->Add_Light(Vector3f(-30, 30, 30), kA, kD, kS);
            // opengl_window->Add_Light(Vector3f(30, 30, 30), kA, kD, kS);

            {
                opengl_window->Add_Material(0,
                                            Vector3f(0.f, 0.f, 0.f),
                                            Vector3f(0.f, 0.f, 0.f),
                                            Vector3f(0.f, 0.f, 0.f),
                                            0.f);
                opengl_window->Add_Material(1,
                                            Vector3f(0.01f, 0.01f, 0.01f),
                                            Vector3f(0.1f, 0.1f, 0.1f),
                                            Vector3f(.01f, .01f, .01f),
                                            0.f);
                opengl_window->Add_Material(2,
                                            Vector3f(0.01f, 0.01f, 0.01f),
                                            Vector3f(0.05f, 0.05f, 0.05f),
                                            Vector3f(.01f, .01f, .01f),
                                            0.f);
                opengl_window->Add_Material(3,
                                            Vector3f(0.1f, 0.1f, 0.1f),
                                            Vector3f(.5f, .5f, .5f),
                                            Vector3f(0.f, 0.f, 0.f),
                                            0.f);
            }

            {
                opengl_window->Add_Portal(Vector4f(-79, 4, 1.5, 0),
                                          Vector4f(0, -4, -3, 0),
                                          Vector4f(1, 0, 0, 0));

                opengl_window->Add_Portal(Vector4f(1.5, 4, -79, 0),
                                          Vector4f(-3, -4, 0, 0),
                                          Vector4f(0, 0, 1, 0));

                opengl_window->Add_Portal(Vector4f(79, 4, -1.5, 0),
                                          Vector4f(0, -4, 3, 0),
                                          Vector4f(-1, 0, 0, 0));

                opengl_window->Add_Portal(Vector4f(-1.5, 4, 79, 0),
                                          Vector4f(3, -4, 0, 0),
                                          Vector4f(0, 0, -1, 0));
            }

            screen_cover = Add_Interactive_Object<OpenGLScreenCover>();
            Set_Polygon_Mode(screen_cover, PolygonMode::Fill);
            Uniform_Update();

            screen_cover->Add_Texture("pyramid_color", OpenGLTextureLibrary::Get_Texture("bricks_color"));
            screen_cover->Add_Texture("pyramid_normal", OpenGLTextureLibrary::Get_Texture("bricks_normal"));
            screen_cover->Add_Texture("floor_color", OpenGLTextureLibrary::Get_Texture("floor_color"));
            screen_cover->Add_Texture("floor_normal", OpenGLTextureLibrary::Get_Texture("floor_normal"));
            screen_cover->Add_Texture("sand_color", OpenGLTextureLibrary::Get_Texture("sand_color"));
        }

        {
            glm::mat4 t = glm::transpose(glm::mat4(
                1, 0, 0, 0,
                0, 1, 0, 0,
                0, 0, 1, 0,
                0, 0, 0, 1));
            auto pyramid = Add_Obj_Mesh_Object("obj/pyramid.obj");
            Add_Vertices(pyramid, t, 1);
        }

        {
            glm::mat4 t = glm::transpose(glm::mat4(
                2, 0, 0, 0,
                0, 1, 0, -9.5,
                0, 0, 2, 0,
                0, 0, 0, 1));
            auto floor = Add_Obj_Mesh_Object("obj/floor.obj");
            Add_Vertices(floor, t, 2);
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

            glm::mat4 t = glm::transpose(glm::mat4(
                1, 0, 0, 0,
                0, 1, 0, 0,
                0, 0, 1, 0,
                0, 0, 0, 1));
            auto sand = Add_Tri_Mesh_Object(vertices, elements);
            Add_Vertices(sand, t, 3);
        }

        screen_cover->use_tex = true;
        screen_cover->Set_Data_Refreshed();
        screen_cover->Initialize();
        screen_cover->Add_Shader_Program(OpenGLShaderLibrary::Get_Shader("rt"));
        screen_cover->Set_Triangle_Vertices(triangleVerts);
        screen_cover->Set_Tangent_Vectors(tangentVecs);

        Toggle_Play();
    }

    void Add_Vertices(OpenGLTriangleMesh *obj, glm::mat4 t, int txID)
    {
        for (const auto &face : obj->mesh.Elements())
        {
            for (int corner = 0; corner < 3; ++corner)
            {
                const auto &v = obj->mesh.Vertices()[face[corner]];
                glm::vec4 worldPos = t * glm::vec4(
                                             static_cast<float>(v[0]),
                                             static_cast<float>(v[1]),
                                             static_cast<float>(v[2]),
                                             1);
                worldPos.w = txID;
                triangleVerts.emplace_back(worldPos);
            }
        }

        for (const auto &tan : obj->mesh.Tangents())
        {
            tangentVecs.emplace_back(t * glm::vec4(
                                             static_cast<float>(tan[0]),
                                             static_cast<float>(tan[1]),
                                             static_cast<float>(tan[2]),
                                             static_cast<float>(tan[3])));
        }

        mesh_object_array.push_back(obj);
    }

    //// Update the uniformed variables used in shader
    void Uniform_Update()
    {
        screen_cover->setResolution((float)Win_Width(), (float)Win_Height());
        screen_cover->setTime(GLfloat(clock() - startTime) / CLOCKS_PER_SEC);
        screen_cover->setFrame(frame++);
    }

    //// add mesh object by reading an .obj file
    OpenGLTriangleMesh *Add_Obj_Mesh_Object(std::string obj_file_name)
    {
        auto mesh_obj = Add_Interactive_Object<OpenGLTriangleMesh>();
        Array<std::shared_ptr<TriangleMesh<3>>> meshes;
        // Obj::Read_From_Obj_File(obj_file_name, meshes);
        Obj::Read_From_Obj_File_Discrete_Triangles(obj_file_name, meshes);

        mesh_obj->mesh = *meshes[0];
        mesh_obj->visible = false;
        std::cout << "load tri_mesh from obj file, #vtx: " << mesh_obj->mesh.Vertices().size() << ", #ele: " << mesh_obj->mesh.Elements().size() << std::endl;

        mesh_object_array.push_back(mesh_obj);
        return mesh_obj;
    }

    //// add mesh object by reading an array of vertices and an array of elements
    OpenGLTriangleMesh *Add_Tri_Mesh_Object(const std::vector<Vector3> &vertices, const std::vector<Vector3i> &elements)
    {
        auto obj = Add_Interactive_Object<OpenGLTriangleMesh>();
        obj->visible = false;
        mesh_object_array.push_back(obj);
        // set up vertices and elements
        obj->mesh.Vertices() = vertices;
        obj->mesh.Elements() = elements;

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