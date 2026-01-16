#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <iostream>
#include <vector>
#include <string>

// Структура вершины
struct Vertex {
    glm::vec3 Position;
    glm::vec3 Normal;
    glm::vec2 TexCoords;
};

// Структура для модели
struct Model {
    unsigned int VAO = 0, VBO = 0, EBO = 0;
    unsigned int textureID = 0;
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    std::string name;
};

struct CloudInstance {
    glm::vec3 position;
    float speed;
    float scale;
    int type; // 0 или 1
};


// Параметры окна
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// Камера (свободная орбитальная)
float radius = 10.0f;
float yaw = 50.0f;
float pitch = 10.0f;

enum SceneTime {
    EVENING = 0,
    NIGHT = 1
};

SceneTime currentSceneTime = EVENING;

// защита от многократного переключения при удержании клавиши
bool nightKeyPressed = false;

// Время
double lastTime = 0.0;

// Модели
Model islandModel;
Model houseModel;
Model cloudModelA;
Model cloudModelB;
std::vector<CloudInstance> clouds;

// параметры облаков

// Базовый масштаб для каждого типа модели
float cloudBaseScale[2] = {
    0.8f,   // тип 0 (маленькие облака)
    2.2f    // тип 1 (большие облака)
};

// Вертикальный диапазон облаков
float cloudMinHeight = 6.0f;
float cloudMaxHeight = 10.0f;

// Горизонтальный диапазон появления
float cloudSpawnMinX = -45.0f;
float cloudSpawnMaxX =  45.0f;

// Текстура воды
unsigned int waterTextureID = 0;

// Вершинные/фрагментные шейдеры
GLuint compileShader(const char* src, GLenum type) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, 1024, nullptr, log);
        std::cerr << "Shader compile error: " << log << std::endl;
    }
    return shader;
}

// Утилита загрузки текстуры
unsigned int TextureFromFile(const char* path, const std::string& directory) {
    std::string filename = directory + '/' + std::string(path);
    unsigned int textureID;
    glGenTextures(1, &textureID);

    int width, height, nrComponents;
    unsigned char* data = stbi_load(filename.c_str(), &width, &height, &nrComponents, 0);
    if (data) {
        GLenum format = (nrComponents == 3) ? GL_RGB : GL_RGBA;
        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        stbi_image_free(data);
    }
    else {
        std::cerr << "Failed to load texture: " << filename << std::endl;
        stbi_image_free(data);
    }
    return textureID;
}

// Загрузка текстуры воды
unsigned int loadWaterTexture(const std::string& path) {
    std::string waterTexturePath = path;
    
    unsigned int textureID;
    glGenTextures(1, &textureID);
    
    int width, height, nrComponents;
    unsigned char* data = stbi_load(waterTexturePath.c_str(), &width, &height, &nrComponents, 0);
    if (data) {
        GLenum format;
        if (nrComponents == 1) format = GL_RED;
        else if (nrComponents == 3) format = GL_RGB;
        else if (nrComponents == 4) format = GL_RGBA;
        else format = GL_RGB;
        
        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        
        stbi_image_free(data);
    }
    else {
        stbi_image_free(data);
        // Создаем простую текстуру по умолчанию (синие градиенты)
        unsigned char defaultWaterData[] = {
            100, 150, 200, 255,    120, 170, 220, 255,
            120, 170, 220, 255,    100, 150, 200, 255
        };
        
        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, defaultWaterData);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        
    }
    
    return textureID;
}

// функция загрузки модели
void loadModel(const std::string& path, Model& model, const std::string& modelName, const std::string& defaultTexture = "") {
    model.vertices.clear();
    model.indices.clear();
    model.name = modelName;

    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(path, aiProcess_Triangulate | aiProcess_FlipUVs | aiProcess_GenNormals);
    if (!scene || !scene->HasMeshes()) {
        std::cerr << "Error loading model " << modelName << ": " << importer.GetErrorString() << std::endl;
        return;
    }

    std::string directory = path.substr(0, path.find_last_of('/'));
    unsigned int totalVertices = 0;
    unsigned int totalIndices = 0;
    for (unsigned int m = 0; m < scene->mNumMeshes; m++) {
        aiMesh* mesh = scene->mMeshes[m];
        totalVertices += mesh->mNumVertices;
        totalIndices += mesh->mNumFaces * 3;
    }

    model.vertices.reserve(totalVertices);
    model.indices.reserve(totalIndices);

    for (unsigned int m = 0; m < scene->mNumMeshes; m++) {
        aiMesh* mesh = scene->mMeshes[m];
        unsigned int vertexOffset = model.vertices.size();
        for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
            Vertex v;
            v.Position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);
            v.Normal = mesh->HasNormals() ? glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z) : glm::vec3(0.0f, 1.0f, 0.0f);
            if (mesh->mTextureCoords[0]) v.TexCoords = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
            else v.TexCoords = glm::vec2(0.0f);
            model.vertices.push_back(v);
        }
        for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
            for (unsigned int j = 0; j < mesh->mFaces[i].mNumIndices; j++)
                model.indices.push_back(mesh->mFaces[i].mIndices[j] + vertexOffset);
        }
        if (m == 0) {
            aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
            if (material->GetTextureCount(aiTextureType_DIFFUSE) > 0) {
                aiString str; material->GetTexture(aiTextureType_DIFFUSE, 0, &str);
                model.textureID = TextureFromFile(str.C_Str(), directory);
            }
            else if (!defaultTexture.empty()) {
                model.textureID = TextureFromFile(defaultTexture.c_str(), directory);
            }
            else {
                unsigned char defaultColor[] = { 192, 192, 192, 255 };
                glGenTextures(1, &model.textureID);
                glBindTexture(GL_TEXTURE_2D, model.textureID);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, defaultColor);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            }
        }
    }

    glGenVertexArrays(1, &model.VAO);
    glGenBuffers(1, &model.VBO);
    glGenBuffers(1, &model.EBO);

    glBindVertexArray(model.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, model.VBO);
    glBufferData(GL_ARRAY_BUFFER, model.vertices.size() * sizeof(Vertex), model.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, model.EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, model.indices.size() * sizeof(unsigned int), model.indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));
    glEnableVertexAttribArray(2);
}

// Создание плоскости воды
unsigned int waterVAO = 0, waterVBO = 0;
unsigned int createWaterPlaneGrid(int N = 100, float size = 60.0f) {
    std::vector<float> verts;

    for (int z = 0; z < N; z++) {
        for (int x = 0; x < N; x++) {
            float x0 = -size/2 + size * x / N;
            float z0 = -size/2 + size * z / N;
            float x1 = -size/2 + size * (x+1) / N;
            float z1 = -size/2 + size * (z+1) / N;

            float quad[] = {
                x0,0,z0, 0,1,0, 0,0,
                x1,0,z0, 0,1,0, 1,0,
                x1,0,z1, 0,1,0, 1,1,

                x0,0,z0, 0,1,0, 0,0,
                x1,0,z1, 0,1,0, 1,1,
                x0,0,z1, 0,1,0, 0,1
            };
            verts.insert(verts.end(), quad, quad + 48);
        }
    }

    glGenVertexArrays(1, &waterVAO);
    glGenBuffers(1, &waterVBO);
    glBindVertexArray(waterVAO);
    glBindBuffer(GL_ARRAY_BUFFER, waterVBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size()*sizeof(float), verts.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(6*sizeof(float)));
    glEnableVertexAttribArray(2);

    return verts.size() / 8;
}

const char* modelVert = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aTexCoords;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
out vec2 TexCoords;
out vec3 FragPos;
out vec3 Normal;
void main(){
    FragPos = vec3(model * vec4(aPos,1.0));
    Normal = mat3(transpose(inverse(model))) * aNormal;
    TexCoords = aTexCoords;
    gl_Position = projection * view * vec4(FragPos,1.0);
}
)";

const char* modelFrag = R"(
#version 330 core

in vec2 TexCoords;
in vec3 FragPos;
in vec3 Normal;

out vec4 FragColor;

uniform sampler2D texture_diffuse1;
uniform vec3 viewPos;

/* НАСТРОЙКИ СЦЕНЫ */
uniform vec3 sunDirection;   // направление солнца (нормализованное)
uniform vec3 sunColor;       // цвет солнца
uniform vec3 skyColor;       // цвет неба (ambient)

/* Параметры */
uniform float ambientStrength;
uniform float specularStrength;

void main()
{
    vec3 albedo = texture(texture_diffuse1, TexCoords).rgb;

    vec3 N = normalize(Normal);
    vec3 V = normalize(viewPos - FragPos);
    vec3 L = normalize(-sunDirection);

    /* ===== AMBIENT (НЕБО) ===== */
    vec3 ambient = skyColor * ambientStrength;

    /* ===== DIFFUSE ===== */
    float NdotL = max(dot(N, L), 0.0);
    vec3 diffuse = sunColor * NdotL;

    /* ===== SPECULAR (Blinn-Phong) ===== */
    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 64.0);
    vec3 specular = sunColor * spec * specularStrength;

    vec3 color = (ambient + diffuse + specular) * albedo;

    /* ===== ATMOSPHERIC FADE ===== */
    float dist = length(viewPos - FragPos);
    float fog = clamp(dist / 120.0, 0.0, 1.0);
    color = mix(color, skyColor, fog * 0.35);

    FragColor = vec4(color, 1.0);
}

)";

const char* waterVert = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aTexCoords;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform float time;
uniform vec3 viewPos;
uniform float waterBaseLevel;   // Базовый уровень воды (Y)
uniform float waterMinLevel;    // Минимально допустимый Y
uniform float waterMaxLevel;    // Максимально допустимый Y
uniform float waveAmplitude;    // Общая сила волн


out vec2 TexCoords;
out vec3 FragPos;
out vec3 Normal;
out vec3 ViewPos;

// Функция псевдорандома для шума
float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

// Интерполированный шум
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(a, b, u.x) + (c - a) * u.y * (1.0 - u.x) + (d - b) * u.x * u.y;
}

// Фрактальный шум (несколько октав)
float fbm(vec2 p) {
    float value = 0.0;
    float amplitude = 0.5;
    float frequency = 1.0;
    
    for (int i = 0; i < 4; i++) {
        value += amplitude * noise(p * frequency + vec2(time * 0.5));
        amplitude *= 0.5;
        frequency *= 2.0;
    }
    return value;
}

void main(){
    vec3 p = aPos;
    
    // Базовые волны (синусы)
    float wave1 = sin(p.x * 0.2 + time * 1.2) * 0.5;
    float wave2 = sin(p.z * 0.15 + time * 0.8) * 0.3;
    float wave3 = sin((p.x + p.z) * 0.1 + time * 0.5) * 0.2;
    
    // Добавляем шум для более естественных волн
    float noiseWave = fbm(p.xz * 0.1) * 0.4;
    
    // Комбинируем волны
    float waveHeight = (wave1 + wave2 + wave3 + noiseWave) * waveAmplitude;

    // Базовый уровень + волны
    float finalHeight = waterBaseLevel + waveHeight;

    finalHeight = mix(
    finalHeight,
    clamp(finalHeight, waterMinLevel, waterMaxLevel),
    0.7
    );

    p.y = finalHeight;

    
    // Вычисляем производные для нормали (с учетом шума)
    float ddx = cos(p.x * 0.2 + time * 1.2) * 0.1 + 
                cos((p.x + p.z) * 0.1 + time * 0.5) * 0.02;
    
    float ddz = cos(p.z * 0.15 + time * 0.8) * 0.045 + 
                cos((p.x + p.z) * 0.1 + time * 0.5) * 0.02;
    
    // Корректируем нормаль с учетом производных
    vec3 modifiedNormal = normalize(vec3(-ddx, 1.0, -ddz));
    
    // Преобразуем в мировые координаты
    FragPos = vec3(model * vec4(p, 1.0));
    Normal = mat3(transpose(inverse(model))) * modifiedNormal;
    TexCoords = aTexCoords * 8.0; // Масштабируем текстурные координаты
    
    // Используем переданную позицию камеры
    ViewPos = viewPos;
    
    gl_Position = projection * view * model * vec4(p, 1.0);
}
)";

const char* waterFrag = R"(
#version 330 core
in vec2 TexCoords;
in vec3 FragPos;
in vec3 Normal;
in vec3 ViewPos;

out vec4 FragColor;

uniform float time;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform sampler2D waterTexture;
uniform int sceneTime; // 0 = вечер, 1 = ночь



// Функция псевдорандома для шума
float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

// Интерполированный шум
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(a, b, u.x) + (c - a) * u.y * (1.0 - u.x) + (d - b) * u.x * u.y;
}

// Фрактальный шум для поверхности
float fbm(vec2 p) {
    float value = 0.0;
    float amplitude = 0.5;
    float frequency = 1.0;
    
    for (int i = 0; i < 4; i++) {
        value += amplitude * noise(p * frequency);
        amplitude *= 0.5;
        frequency *= 2.0;
    }
    return value;
}

void main(){
    // Получаем цвет из текстуры воды
    vec2 texCoord = TexCoords + vec2(time * 0.01, time * 0.005); // Плавное движение текстуры
    vec4 texColor = texture(waterTexture, texCoord);
    
    // Базовый цвет воды (используется как fallback и для смешивания)
    vec3 deepColor;
    vec3 shallowColor;

    if (sceneTime == 0) {
        // ===== ВЕЧЕР =====
        deepColor    = vec3(0.02, 0.12, 0.32);
        shallowColor = vec3(0.15, 0.45, 0.75);
    } else {
        // ===== НОЧЬ =====
        deepColor    = vec3(0.001, 0.01, 0.07);
        shallowColor = vec3(0.05, 0.06, 0.18);
    }

    
    // Добавляем шум к цвету для более естественного вида
    vec2 noiseCoord = FragPos.xz * 0.2 + time * 0.1;
    float waterNoise = fbm(noiseCoord) * 0.1;
    
    // Простое освещение
    vec3 lightColor = vec3(1.0, 1.0, 0.9);
    
    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(lightPos - FragPos);
    
    // Диффузное освещение
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * lightColor;
    
    // Отраженное освещение (блики)
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 64.0);
    vec3 specular = 0.3 * spec * lightColor;
    
    // Френелевский эффект
    float fresnelPower = (sceneTime == 0) ? 2.0 : 4.0;
    float fresnel = pow(1.0 - max(dot(norm, viewDir), 0.0), fresnelPower);

    
    // Рябь на основе времени и позиции
    float ripple = sin(TexCoords.x * 20.0 + time * 3.0) * 
                   sin(TexCoords.y * 20.0 + time * 2.0) * 0.05;
    
    // Смешиваем цвета: текстура + базовые цвета + шум
    vec3 baseColor = mix(shallowColor, deepColor, fresnel);
    
    // Комбинируем текстуру с базовым цветом (можно регулировать коэффициент смешивания)
    float textureStrength = 0.5; // Сила влияния текстуры (0.0 - только базовый цвет, 1.0 - только текстура)
    vec3 waterColor = mix(baseColor, texColor.rgb, textureStrength);
    
    // Добавляем шум и рябь
    waterColor += vec3(waterNoise) + vec3(ripple);
    
    // Итоговый цвет с освещением
    float ambientStrength = (sceneTime == 0) ? 0.12 : 0.04;
    float diffuseStrength = (sceneTime == 0) ? 1.0  : 0.35;
    float specStrength    = (sceneTime == 0) ? 1.0  : 0.15;

    vec3 lighting =
        ambientStrength +
        diffuse * diffuseStrength +
        specular * specStrength;

    vec3 result = lighting * waterColor;

    
    // Прозрачность: берем из текстуры или используем вычисленную
    float alpha = texColor.a > 0.0 ? texColor.a * 0.9 : (0.7 + fresnel * 0.2);
    
    FragColor = vec4(result, alpha);
}
)";
void applySceneLighting(GLuint modelProgram) {
    glUseProgram(modelProgram);

    if (currentSceneTime == EVENING) {
        //вечер
        glm::vec3 sunDir = glm::normalize(glm::vec3(-0.3f, -1.0f, -0.2f));

        glUniform3fv(glGetUniformLocation(modelProgram, "sunDirection"), 1, glm::value_ptr(sunDir));
        glUniform3f(glGetUniformLocation(modelProgram, "sunColor"), 1.0f, 0.6f, 0.3f);
        glUniform3f(glGetUniformLocation(modelProgram, "skyColor"), 0.45f, 0.65f, 0.9f);

        glUniform1f(glGetUniformLocation(modelProgram, "ambientStrength"), 0.1f);
        glUniform1f(glGetUniformLocation(modelProgram, "specularStrength"), 0.2f);

        glClearColor(0.55f, 0.78f, 0.95f, 1.0f);
    }
    else {
        //ночь
        glm::vec3 moonDir = glm::normalize(glm::vec3(-0.2f, -1.0f, 0.1f));

        glUniform3fv(glGetUniformLocation(modelProgram, "sunDirection"), 1, glm::value_ptr(moonDir));
        glUniform3f(glGetUniformLocation(modelProgram, "sunColor"), 0.35f, 0.3f, 0.6f);
        glUniform3f(glGetUniformLocation(modelProgram, "skyColor"), 0.05f, 0.08f, 0.15f);

        glUniform1f(glGetUniformLocation(modelProgram, "ambientStrength"), 0.25f);
        glUniform1f(glGetUniformLocation(modelProgram, "specularStrength"), 0.05f);

        glClearColor(0.03f, 0.05f, 0.1f, 1.0f);
    }
}


// Управление
void processInput(GLFWwindow* window, float deltaTime) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) yaw -= 40.0f * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) yaw += 40.0f * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) pitch += 30.0f * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) pitch -= 30.0f * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) radius = std::max(3.0f, radius - 10.0f * deltaTime);
    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) radius = std::min(100.0f, radius + 10.0f * deltaTime);
    if (glfwGetKey(window, GLFW_KEY_N) == GLFW_PRESS && !nightKeyPressed) {
        nightKeyPressed = true;
        currentSceneTime = (currentSceneTime == EVENING) ? NIGHT : EVENING;
    }
    if (glfwGetKey(window, GLFW_KEY_N) == GLFW_RELEASE) {
        nightKeyPressed = false;
    }
}

float getDeltaTime() {
    double current = glfwGetTime();
    float dt = float(current - lastTime);
    lastTime = current;
    return dt;
}

int main() {
    // Инициализация GLFW
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Island Scene with Textured Water", nullptr, nullptr);
    if (!window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) { std::cerr << "Failed to initialize GLEW" << std::endl; return -1; }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FRAMEBUFFER_SRGB);


    // Компиляция шейдеров
    GLuint mv = compileShader(modelVert, GL_VERTEX_SHADER);
    GLuint mf = compileShader(modelFrag, GL_FRAGMENT_SHADER);
    GLuint modelProgram = glCreateProgram();
    glAttachShader(modelProgram, mv); glAttachShader(modelProgram, mf); glLinkProgram(modelProgram);
    glDeleteShader(mv); glDeleteShader(mf);

    GLuint wv = compileShader(waterVert, GL_VERTEX_SHADER);
    GLuint wf = compileShader(waterFrag, GL_FRAGMENT_SHADER);
    GLuint waterProgram = glCreateProgram();
    glAttachShader(waterProgram, wv); glAttachShader(waterProgram, wf); glLinkProgram(waterProgram);
    glDeleteShader(wv); glDeleteShader(wf);

    // Загрузка моделей
    loadModel(std::string(MODEL_DIR) + "/CHAHIN_ISLAND.obj", islandModel, "Island");
    loadModel(std::string(MODEL_DIR) + "/PUSHILIN_house.obj", houseModel, "House");
    loadModel(std::string(MODEL_DIR) + "/cloud2.obj", cloudModelA, "CloudA");
    loadModel(std::string(MODEL_DIR) + "/model.obj", cloudModelB, "CloudB");

    // создание облаков
    clouds.clear();

    const int CLOUD_COUNT = 14;
    for (int i = 0; i < CLOUD_COUNT; ++i) {
    CloudInstance c;
    c.type = i % 2;

    c.position.x = cloudSpawnMinX +
        (float)(rand()) / RAND_MAX * (cloudSpawnMaxX - cloudSpawnMinX);

    c.position.y = cloudMinHeight +
        (float)(rand()) / RAND_MAX * (cloudMaxHeight - cloudMinHeight);

    c.position.z = -30.0f + (float)(rand() % 6000) / 100.0f;

    c.speed = 0.4f + (float)(rand()) / RAND_MAX * 0.6f;

    float randomScale = 0.85f + (float)(rand()) / RAND_MAX * 0.3f;
    c.scale = cloudBaseScale[c.type] * randomScale;

    clouds.push_back(c);
}
    // Загрузка текстуры воды
    waterTextureID = loadWaterTexture(std::string(MODEL_DIR) + "/water.jpg");

    // Создаем воду
    int waterVertexCount = createWaterPlaneGrid(200, 80.0f);

    std::cout << "Управление: A/D поворот, W/S наклон, стрелки вверх/вниз - приближение/удаление, Esc - выход, N - переключить время суток\n";
    lastTime = glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        float dt = getDeltaTime();
        processInput(window, dt);
        applySceneLighting(modelProgram);

        // камера-орбита
        float camX = radius * cos(glm::radians(pitch)) * cos(glm::radians(yaw));
        float camY = radius * sin(glm::radians(pitch));
        float camZ = radius * cos(glm::radians(pitch)) * sin(glm::radians(yaw));
        glm::mat4 view = glm::lookAt(glm::vec3(camX, camY, camZ), glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 200.0f);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        float cloudDelta = dt;

        for (auto& c : clouds) {
            c.position.x += c.speed * cloudDelta;
            if (c.position.x > 45.0f) {
                c.position.x = -45.0f;
            }
        }

        // Рендер острова
        if (!islandModel.vertices.empty()) {
            glUseProgram(modelProgram);
            glm::mat4 model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(0.0f, -0.5f, 0.0f));
            model = glm::scale(model, glm::vec3(0.3f));
            glUniformMatrix4fv(glGetUniformLocation(modelProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
            glUniformMatrix4fv(glGetUniformLocation(modelProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(glGetUniformLocation(modelProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
            glUniform3f(glGetUniformLocation(modelProgram, "lightPos"), 10.0f, 15.0f, 10.0f);
            glUniform3f(glGetUniformLocation(modelProgram, "viewPos"), camX, camY, camZ);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, islandModel.textureID);
            glUniform1i(glGetUniformLocation(modelProgram, "texture_diffuse1"), 0);

            glBindVertexArray(islandModel.VAO);
            glDrawElements(GL_TRIANGLES, (GLsizei)islandModel.indices.size(), GL_UNSIGNED_INT, 0);
        }

        // Рендер дома
        if (!houseModel.vertices.empty()) {
            glUseProgram(modelProgram);
            glm::mat4 m2 = glm::mat4(1.0f);
            m2 = glm::translate(m2, glm::vec3(0.5f, 0.5f, 0.0f));
            m2 = glm::scale(m2, glm::vec3(1.7f));
            glUniformMatrix4fv(glGetUniformLocation(modelProgram, "model"), 1, GL_FALSE, glm::value_ptr(m2));
            glUniformMatrix4fv(glGetUniformLocation(modelProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(glGetUniformLocation(modelProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
            glUniform3f(glGetUniformLocation(modelProgram, "lightPos"), 10.0f, 15.0f, 10.0f);
            glUniform3f(glGetUniformLocation(modelProgram, "viewPos"), camX, camY, camZ);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, houseModel.textureID);
            glUniform1i(glGetUniformLocation(modelProgram, "texture_diffuse1"), 0);

            glBindVertexArray(houseModel.VAO);
            glDrawElements(GL_TRIANGLES, (GLsizei)houseModel.indices.size(), GL_UNSIGNED_INT, 0);
        }

        // рендер облаков
        glUseProgram(modelProgram);
        glUniformMatrix4fv(glGetUniformLocation(modelProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(modelProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3f(glGetUniformLocation(modelProgram, "lightPos"), 10.0f, 30.0f, 10.0f);
        glUniform3f(glGetUniformLocation(modelProgram, "viewPos"), camX, camY, camZ);

        for (const auto& c : clouds) {
            Model& cloudModel = (c.type == 0) ? cloudModelA : cloudModelB;
            if (cloudModel.vertices.empty()) continue;

            glm::mat4 cloudMat = glm::mat4(1.0f);
            cloudMat = glm::translate(cloudMat, c.position);
            cloudMat = glm::scale(cloudMat, glm::vec3(c.scale));

            glUniformMatrix4fv(glGetUniformLocation(modelProgram, "model"), 1, GL_FALSE, glm::value_ptr(cloudMat));

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, cloudModel.textureID);
            glUniform1i(glGetUniformLocation(modelProgram, "texture_diffuse1"), 0);

            glBindVertexArray(cloudModel.VAO);
            glDrawElements(GL_TRIANGLES, (GLsizei)cloudModel.indices.size(), GL_UNSIGNED_INT, 0);
        }

        // Рендер воды
        glUseProgram(waterProgram);
        glm::mat4 waterModel = glm::mat4(1.0f);
        waterModel = glm::translate(waterModel, glm::vec3(0.0f, -1.5f, 0.0f));
        glUniformMatrix4fv(glGetUniformLocation(waterProgram, "model"), 1, GL_FALSE, glm::value_ptr(waterModel));
        glUniformMatrix4fv(glGetUniformLocation(waterProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(waterProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniform1f(glGetUniformLocation(waterProgram, "time"), (float)glfwGetTime());
        glUniform3f(glGetUniformLocation(waterProgram, "lightPos"), 10.0f, 15.0f, 10.0f);
        glUniform3f(glGetUniformLocation(waterProgram, "viewPos"), camX, camY, camZ);
        glUniform1f(glGetUniformLocation(waterProgram, "waterBaseLevel"), 0.0f);
        glUniform1f(glGetUniformLocation(waterProgram, "waterMinLevel"),  0.1f);
        glUniform1f(glGetUniformLocation(waterProgram, "waterMaxLevel"),  0.3f);
        glUniform1f(glGetUniformLocation(waterProgram, "waveAmplitude"),  0.4f);

        glUniform1i(
        glGetUniformLocation(waterProgram, "sceneTime"),
        (currentSceneTime == EVENING) ? 0 : 1
        );

        // Привязываем текстуру воды
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, waterTextureID);
        glUniform1i(glGetUniformLocation(waterProgram, "waterTexture"), 1);

        glBindVertexArray(waterVAO);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glDrawArrays(GL_TRIANGLES, 0, waterVertexCount);

        glDisable(GL_BLEND);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Очистка
    if (islandModel.VAO) glDeleteVertexArrays(1, &islandModel.VAO);
    if (islandModel.VBO) glDeleteBuffers(1, &islandModel.VBO);
    if (islandModel.EBO) glDeleteBuffers(1, &islandModel.EBO);
    if (houseModel.VAO) glDeleteVertexArrays(1, &houseModel.VAO);
    if (houseModel.VBO) glDeleteBuffers(1, &houseModel.VBO);
    if (houseModel.EBO) glDeleteBuffers(1, &houseModel.EBO);
    if (waterVAO) glDeleteVertexArrays(1, &waterVAO);
    if (waterVBO) glDeleteBuffers(1, &waterVBO);
    if (waterTextureID) glDeleteTextures(1, &waterTextureID);

    glDeleteProgram(modelProgram);
    glDeleteProgram(waterProgram);

    glfwTerminate();
    return 0;
}