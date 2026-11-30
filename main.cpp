#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>
#include <random>
#include <string>
#include <sstream>
#include <iomanip>
#include <cmath>

#include "Shader.h"
#include "Camera.h"

const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

Camera camera(glm::vec3(0.0f, 1.7f, 0.0f));
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

int gridSize = 7;
float cellSize = 5.0f;


struct Room {
    glm::vec2 min;
    glm::vec2 max;
    float floorY;
    bool hasLight;
};

struct Light {
    glm::vec3 position;
    glm::vec3 color;
};

std::vector<Room> rooms;
std::vector<Light> lights;

std::mt19937 rng(12345);
const int GRID_SIZE = 7;
const float CELL_SIZE = 5.0f;
bool isRoomGrid[GRID_SIZE][GRID_SIZE] = { false };

float randFloat(float a, float b) {
    std::uniform_real_distribution<float> dist(a, b);
    return dist(rng);
}

int randInt(int a, int b) {
    std::uniform_int_distribution<int> dist(a, b);
    return dist(rng);
}

struct Vertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 tex;
};

std::vector<Vertex> vertices;
std::vector<unsigned int> indices;

void addQuad(glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, glm::vec3 p4,
    glm::vec3 normal, glm::vec2 uvScale) {
    unsigned int base = vertices.size();

    // 根据法线自动算 UV 方向
    auto uv = [&](glm::vec3 p) -> glm::vec2 {
        if (fabs(normal.y) > 0.5f) return glm::vec2(p.x, p.z) * uvScale;
        if (fabs(normal.x) > 0.5f) return glm::vec2(p.z, p.y) * uvScale;
        return glm::vec2(p.x, p.y) * uvScale;
        };

    vertices.push_back({ p1, normal, uv(p1) });
    vertices.push_back({ p2, normal, uv(p2) });
    vertices.push_back({ p3, normal, uv(p3) });
    vertices.push_back({ p4, normal, uv(p4) });

    indices.push_back(base + 0); indices.push_back(base + 1); indices.push_back(base + 2);
    indices.push_back(base + 2); indices.push_back(base + 3); indices.push_back(base + 0);
}

void addBoxWalls(const Room& r, float wallHeight, bool wallN, bool wallS, bool wallW, bool wallE) {
    float x1 = r.min.x, x2 = r.max.x;
    float z1 = r.min.y, z2 = r.max.y;
    float y1 = r.floorY, y2 = r.floorY + wallHeight;

    // 墙壁厚度 如果有门洞，就不画这堵墙
    if (wallW) addQuad({ x1,y1,z1 }, { x1,y1,z2 }, { x1,y2,z2 }, { x1,y2,z1 }, { 1,0,0 }, { 1,1 });
    if (wallE) addQuad({ x2,y1,z1 }, { x2,y1,z2 }, { x2,y2,z2 }, { x2,y2,z1 }, { -1,0,0 }, { 1,1 });
    if (wallN) addQuad({ x1,y1,z1 }, { x2,y1,z1 }, { x2,y2,z1 }, { x1,y2,z1 }, { 0,0,1 }, { 1,1 });
    if (wallS) addQuad({ x1,y1,z2 }, { x2,y1,z2 }, { x2,y2,z2 }, { x1,y2,z2 }, { 0,0,-1 }, { 1,1 });

    // 地板（支持斜坡）
    addQuad({ x1,y1,z1 }, { x2,y1,z1 }, { x2,y1,z2 }, { x1,y1,z2 }, { 0,1,0 }, { 0.2f,0.2f });
    // 天花板
    addQuad({ x1,y2,z1 }, { x2,y2,z1 }, { x2,y2,z2 }, { x1,y2,z2 }, { 0,-1,0 }, { 0.2f,0.2f });
}

// 随机生成布局 
void generateLayout() {
    rooms.clear();
    lights.clear();
    vertices.clear();
    indices.clear();

    const float WALL_H = 2.8f;

    // 初始化全局网格
    for (int x = 0; x < GRID_SIZE; ++x)
        for (int z = 0; z < GRID_SIZE; ++z)
            isRoomGrid[x][z] = false;

 
    int midRow = GRID_SIZE / 2;
    for (int x = 0; x < GRID_SIZE; ++x) isRoomGrid[x][midRow] = true;

    for (int x = 1; x < GRID_SIZE; x += 2) {
        int len = randInt(1, 3);
        for (int z = 1; z <= len; ++z) {
            if (midRow + z < GRID_SIZE) isRoomGrid[x][midRow + z] = true;
            if (midRow - z >= 0) isRoomGrid[x][midRow - z] = true;
        }
    }

    // 生成房间和墙壁
    for (int x = 0; x < GRID_SIZE; ++x) {
        for (int z = 0; z < GRID_SIZE; ++z) {
            if (!isRoomGrid[x][z]) continue;

            Room r;
            float offsetX = (x - GRID_SIZE / 2.0f) * CELL_SIZE;
            float offsetZ = (z - GRID_SIZE / 2.0f) * CELL_SIZE;

           
            r.min = glm::vec2(offsetX - CELL_SIZE / 2.0f, offsetZ - CELL_SIZE / 2.0f);
            r.max = glm::vec2(offsetX + CELL_SIZE / 2.0f, offsetZ + CELL_SIZE / 2.0f);

            float slope = 0.0f;
            if ((x + z) % 5 == 0) slope = -0.8f;
            if ((x + z) % 7 == 0) slope = 0.8f;

            r.floorY = slope;
            r.hasLight = true;
            rooms.push_back(r);

            bool wallW = (x == 0) || !isRoomGrid[x - 1][z];
            bool wallE = (x == GRID_SIZE - 1) || !isRoomGrid[x + 1][z];
            bool wallN = (z == 0) || !isRoomGrid[x][z - 1];
            bool wallS = (z == GRID_SIZE - 1) || !isRoomGrid[x][z + 1];

            addBoxWalls(r, WALL_H, wallN, wallS, wallW, wallE);

            // 如果这个房间有坡，在房间中心生成一个倾斜地板
            if (slope != 0.0f) {
                glm::vec3 p1 = { r.min.x, r.floorY, r.min.y };
                glm::vec3 p2 = { r.max.x, r.floorY, r.min.y };
                glm::vec3 p3 = { r.max.x, 0.0f, r.max.y };
                glm::vec3 p4 = { r.min.x, 0.0f, r.max.y };
                addQuad(p1, p2, p3, p4, { 0,1,0 }, { 0.2f,0.2f });
            }

            if (r.hasLight) {
                float jitterX = randFloat(-0.5f, 0.5f);
                float jitterZ = randFloat(-0.5f, 0.5f);
                glm::vec3 lightColor = glm::vec3(1.0f, 0.95f, 0.8f);
                if ((x + z) % 4 == 0) lightColor = glm::vec3(0.6f, 0.55f, 0.4f);
                lights.push_back({ glm::vec3(offsetX + jitterX, r.floorY + 2.6f, offsetZ + jitterZ), lightColor });
            }
        }
    }

    // 灯罩几何
    for (const auto& l : lights) {
        glm::vec3 p = l.position;
        float s = 0.15f;
        addQuad({ p.x - s,p.y - s,p.z - s }, { p.x + s,p.y - s,p.z - s }, { p.x + s,p.y + s,p.z - s }, { p.x - s,p.y + s,p.z - s }, { 0,0,1 }, { 1,1 });
        addQuad({ p.x - s,p.y - s,p.z + s }, { p.x + s,p.y - s,p.z + s }, { p.x + s,p.y + s,p.z + s }, { p.x - s,p.y + s,p.z + s }, { 0,0,-1 }, { 1,1 });
        addQuad({ p.x - s,p.y - s,p.z - s }, { p.x - s,p.y - s,p.z + s }, { p.x - s,p.y + s,p.z + s }, { p.x - s,p.y + s,p.z - s }, { 1,0,0 }, { 1,1 });
        addQuad({ p.x + s,p.y - s,p.z - s }, { p.x + s,p.y - s,p.z + s }, { p.x + s,p.y + s,p.z + s }, { p.x + s,p.y + s,p.z - s }, { -1,0,0 }, { 1,1 });
        addQuad({ p.x - s,p.y - s,p.z - s }, { p.x + s,p.y - s,p.z - s }, { p.x + s,p.y - s,p.z + s }, { p.x - s,p.y - s,p.z + s }, { 0,1,0 }, { 1,1 });
        addQuad({ p.x - s,p.y + s,p.z - s }, { p.x + s,p.y + s,p.z - s }, { p.x + s,p.y + s,p.z + s }, { p.x - s,p.y + s,p.z + s }, { 0,-1,0 }, { 1,1 });
    }
}
//碰撞 
bool checkCollision(glm::vec3 newPos, float radius = 0.3f) {
    float offsets[4][2] = {
        { radius,  radius },  
        { radius, -radius },   
        {-radius,  radius },   
        {-radius, -radius }    
    };

    for (int i = 0; i < 4; ++i) {
        float testX = newPos.x + offsets[i][0];
        float testZ = newPos.z + offsets[i][1];

        // 将测试点转为网格坐标
        int gx = (int)std::round(testX / CELL_SIZE + GRID_SIZE / 2.0f);
        int gz = (int)std::round(testZ / CELL_SIZE + GRID_SIZE / 2.0f);

        // 如果任何一个角越界或者不是房间，说明会撞墙
        if (gx < 0 || gx >= GRID_SIZE || gz < 0 || gz >= GRID_SIZE) return false;
        if (!isRoomGrid[gx][gz]) return false;
    }

    return true; 
}

// ---------------- 回调 ----------------
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }
    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;
    camera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    camera.Zoom -= yoffset;
    if (camera.Zoom < 1.0f) camera.Zoom = 1.0f;
    if (camera.Zoom > 45.0f) camera.Zoom = 45.0f;
}

// 小地图绘制（2D 正交） 
unsigned int minimapVAO, minimapVBO;
std::vector<float> minimapVerts;

void buildMinimap() {
    minimapVerts.clear();

    // 计算世界坐标范围
    float minX = 1e9, maxX = -1e9, minZ = 1e9, maxZ = -1e9;
    for (const auto& r : rooms) {
        minX = std::min(minX, r.min.x); maxX = std::max(maxX, r.max.x);
        minZ = std::min(minZ, r.min.y); maxZ = std::max(maxZ, r.max.y);
    }
    float cx = (minX + maxX) * 0.5f;
    float cz = (minZ + maxZ) * 0.5f;
    float range = std::max(maxX - minX, maxZ - minZ) * 0.5f + 2.0f;

    // 映射到 NDC 
    auto toNDC = [&](glm::vec2 world) -> glm::vec2 {
        glm::vec2 n = (world - glm::vec2(cx, cz)) / range; // [-1,1]
        return glm::vec2(0.15f + (n.x + 1.0f) * 0.35f,
            0.15f + (n.y + 1.0f) * 0.35f);
        };

    for (const auto& r : rooms) {
        glm::vec2 p1 = toNDC(glm::vec2(r.min.x, r.min.y));
        glm::vec2 p2 = toNDC(glm::vec2(r.max.x, r.min.y));
        glm::vec2 p3 = toNDC(glm::vec2(r.max.x, r.max.y));
        glm::vec2 p4 = toNDC(glm::vec2(r.min.x, r.max.y));

        minimapVerts.push_back(p1.x); minimapVerts.push_back(p1.y);
        minimapVerts.push_back(p2.x); minimapVerts.push_back(p2.y);
        minimapVerts.push_back(p3.x); minimapVerts.push_back(p3.y);
        minimapVerts.push_back(p1.x); minimapVerts.push_back(p1.y);
        minimapVerts.push_back(p3.x); minimapVerts.push_back(p3.y);
        minimapVerts.push_back(p4.x); minimapVerts.push_back(p4.y);
    }

    glGenVertexArrays(1, &minimapVAO);
    glGenBuffers(1, &minimapVBO);
    glBindVertexArray(minimapVAO);
    glBindBuffer(GL_ARRAY_BUFFER, minimapVBO);
    glBufferData(GL_ARRAY_BUFFER, minimapVerts.size() * sizeof(float), minimapVerts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glBindVertexArray(0);
}

int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Backrooms", nullptr, nullptr);
    if (!window) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    Shader sceneShader("shaders/scene.vert", "shaders/scene.frag");
    Shader lightShader("shaders/light.vert", "shaders/light.frag");
    Shader minimapShader("shaders/minimap.vert", "shaders/minimap.frag");

    generateLayout();
    buildMinimap();

    // 上传场景网格
    unsigned int VAO, VBO, EBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tex));

    // 灯光立方体 VAO
    unsigned int lightVAO;
    glGenVertexArrays(1, &lightVAO);
    glBindVertexArray(lightVAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);

    // 设置初始相机位置
    camera.Position = glm::vec3(-2.5f, 1.7f, 0.5f);
    double lastTime = glfwGetTime();
    int frameCount = 0;
    double fpsTime = 0.0;

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // 输入
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        glm::vec3 oldPos = camera.Position;
        float velocity = camera.MovementSpeed * deltaTime;
        glm::vec3 flatFront = glm::normalize(glm::vec3(camera.Front.x, 0.0f, camera.Front.z));
        glm::vec3 flatRight = glm::normalize(glm::cross(flatFront, glm::vec3(0, 1, 0)));

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camera.Position += flatFront * velocity;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camera.Position -= flatFront * velocity;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camera.Position -= flatRight * velocity;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camera.Position += flatRight * velocity;


        // 碰撞检测与滑墙
        if (checkCollision(camera.Position)) {
           
        }
        else {
            camera.Position = oldPos; // 撞墙，退回原位
        }

        // 根据房间地面调整高度
        for (const auto& r : rooms) {
            if (camera.Position.x > r.min.x && camera.Position.x < r.max.x &&
                camera.Position.z > r.min.y && camera.Position.z < r.max.y) {
                camera.Position.y = r.floorY + 1.7f;
                break;
            }
        }

        frameCount++;
        fpsTime += deltaTime;
        if (fpsTime >= 0.5) {
            float fps = frameCount / fpsTime;
            std::stringstream ss;
            ss << "Backrooms | FPS: " << std::fixed << std::setprecision(1) << fps
                << " | Camera: (" << std::setprecision(2) << camera.Position.x << ", "
                << camera.Position.y << ", " << camera.Position.z << ")";
            glfwSetWindowTitle(window, ss.str().c_str());
            frameCount = 0;
            fpsTime = 0.0;
        }

        // 渲染
        glClearColor(0.45f, 0.42f, 0.30f, 1.0f); // 雾色背景
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom),
            (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        glm::mat4 view = camera.GetViewMatrix();

        sceneShader.use();
        sceneShader.setMat4("projection", projection);
        sceneShader.setMat4("view", view);
        sceneShader.setMat4("model", glm::mat4(1.0f));
        sceneShader.setVec3("viewPos", camera.Position);
        sceneShader.setFloat("time", glfwGetTime());

        // 分批渲染：先墙/地/天花板，再灯罩
        sceneShader.setInt("materialType", 0);
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);

        // 灯光
        int lightCount = std::min((int)lights.size(), 4);
        sceneShader.setInt("lightCount", lightCount);
        for (int i = 0; i < lightCount; ++i) {
            std::string base = "lightPos[" + std::to_string(i) + "]";
            sceneShader.setVec3(base, lights[i].position);
            base = "lightColor[" + std::to_string(i) + "]";
            sceneShader.setVec3(base, lights[i].color);
        }

        // 灯罩
        sceneShader.setInt("materialType", 3);
        glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);

        // 小地图
        glDisable(GL_DEPTH_TEST);
        minimapShader.use();
        minimapShader.setVec3("color", glm::vec3(0.8f, 0.8f, 0.6f));
        glBindVertexArray(minimapVAO);
        glDrawArrays(GL_TRIANGLES, 0, minimapVerts.size() / 2);

        
        glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
        glEnable(GL_DEPTH_TEST);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}