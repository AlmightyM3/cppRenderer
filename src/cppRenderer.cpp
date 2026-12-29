#include <iostream>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/gl.h>
#include <glm/glm.hpp>
#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_glfw.h"
#include "box3d/box3d.h"

#include "shader.h"
#include "mesh.h"
#include "texture.h"
#include "camera.h"
#include "transform.h"
#include "framebuffer.h"
#include "renderbuffer.h"


static void OpenGL_ErrorCallback(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, GLchar const* message, void const* user_param) {
	auto const src_str = [source]() {
		switch (source) {
			case GL_DEBUG_SOURCE_API: return "API";
			case GL_DEBUG_SOURCE_WINDOW_SYSTEM: return "WINDOW SYSTEM";
			case GL_DEBUG_SOURCE_SHADER_COMPILER: return "SHADER COMPILER";
			case GL_DEBUG_SOURCE_THIRD_PARTY: return "THIRD PARTY";
			case GL_DEBUG_SOURCE_APPLICATION: return "APPLICATION";
			case GL_DEBUG_SOURCE_OTHER: return "OTHER";
			default: return "SOURCE " + source;
		}
	}();

	auto const type_str = [type]() {
		switch (type) {
			case GL_DEBUG_TYPE_ERROR: return "ERROR";
			case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR: return "DEPRECATED_BEHAVIOR";
			case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR: return "UNDEFINED_BEHAVIOR";
			case GL_DEBUG_TYPE_PORTABILITY: return "PORTABILITY";
			case GL_DEBUG_TYPE_PERFORMANCE: return "PERFORMANCE";
			case GL_DEBUG_TYPE_MARKER: return "MARKER";
			case GL_DEBUG_TYPE_OTHER: return "OTHER";
			default: return "TYPE " + type;
		}
	}();

	auto const severity_str = [severity]() {
		switch (severity) {
			case GL_DEBUG_SEVERITY_NOTIFICATION: return "NOTIFICATION";
			case GL_DEBUG_SEVERITY_LOW: return "LOW";
			case GL_DEBUG_SEVERITY_MEDIUM: return "MEDIUM";
			case GL_DEBUG_SEVERITY_HIGH: return "HIGH";
			default: return "SEVERITY " + severity;
		}
	}();
	std::cerr << src_str << ", " << type_str << ", " << severity_str << ", " << id << ": " << message << std::endl;
}

static void GLFW_ErrorCallback(int error, const char* description) {
	std::cerr << "GLFW ERROR " << error << ": " << description << std::endl;
}

std::unordered_map<int, bool> keys;
static void GLFW_KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
	if (action == GLFW_PRESS) {
		if (key == GLFW_KEY_ESCAPE)
			glfwSetWindowShouldClose(window, GLFW_TRUE);
		keys[key] = true;
	}
	else if (action == GLFW_RELEASE) {
		keys[key] = false;
	}
}

struct {
	int width, height;
	bool changed;
} resizeData;
static void GLFW_ResizeCallback(GLFWwindow* window, int width, int height) {
	resizeData = { width, height, true };
}

int main() {
	// Start glfw
	if (!glfwInit()) {
		std::cerr << "GLFW ERROR: GLFW initialization failed.\n"; // Initialization failed
		return -1;
	}

	// Set error calback for glfw
	glfwSetErrorCallback(GLFW_ErrorCallback);
	glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE); // Enter debug mode for better error messeges.

	// Get the monitor's scale to account for the os resizeing things.
	float xscale, yscale;
	glfwGetMonitorContentScale(glfwGetPrimaryMonitor(), &xscale, &yscale);
	float scale = fmin(xscale, yscale);
	
	// Create the window
	GLFWwindow* window = glfwCreateWindow(1920 / xscale, 1080 / yscale, "cppRenderer", NULL, NULL);
	if (!window) {
		std::cerr << "GLFW ERROR: Window or OpenGL context creation failed.\n";// Window or OpenGL context creation failed
		glfwTerminate();
		return -1;
	}
	// Set callback for user inputs
	glfwSetKeyCallback(window, GLFW_KeyCallback);
	glfwSetFramebufferSizeCallback(window, GLFW_ResizeCallback);


	// Set up OpenGL
	glfwMakeContextCurrent(window);
	glfwSwapInterval(1); // Use v-sync
	int version = gladLoadGL(glfwGetProcAddress);
	std::cout << "GL " << GLAD_VERSION_MAJOR(version) << "." << GLAD_VERSION_MINOR(version) << std::endl;

	glEnable(GL_DEBUG_OUTPUT);
	glDebugMessageCallback(OpenGL_ErrorCallback, nullptr);
	glViewport(0, 0, 1920, 1080);

	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad; 
	// Setup Platform/Renderer backends
	ImGui_ImplGlfw_InitForOpenGL(window, true); // Second param install_callback=true will install GLFW callbacks and chain to existing ones.
	ImGui_ImplOpenGL3_Init();
	ImGui::GetStyle().FontSizeBase = 28.0f / scale;

	glEnable(GL_CULL_FACE);
	glEnable(GL_DEPTH_TEST);

	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.gravity = { 0.0f, -5.0f, 0.0f };
	b3WorldId worldId = b3CreateWorld(&worldDef);

	b3BodyDef groundBodyDef = b3DefaultBodyDef();
	groundBodyDef.position = { 0.0f, -3.0f, 0.0f };
	b3BodyId groundId = b3CreateBody(worldId, &groundBodyDef);
	b3BoxHull groundBox = b3MakeBoxHull(8.0f, 1.0f, 8.0f);
	b3ShapeDef groundShapeDef = b3DefaultShapeDef();
	b3CreateHullShape(groundId, &groundShapeDef, &groundBox.base);

	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.type = b3_dynamicBody;
	bodyDef.position = { 0.0f, 4.0f, 0.0f };
	b3BodyId bodyId = b3CreateBody(worldId, &bodyDef);
	b3BoxHull dynamicBox = b3MakeCubeHull(1.0f);
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.density = 1.0f;
	shapeDef.baseMaterial.friction = 0.3f;
	b3CreateHullShape(bodyId, &shapeDef, &dynamicBox.base);

	Mesh suzanne = Mesh("Suzanne.obj");
	Transform suzanneTransform = Transform(glm::vec3(2.0f, 0.0f, 1.0f));
	Mesh cube = Mesh("Cube.obj");
	Transform cubeTransform = Transform();

	Transform groundTransform = Transform({ 0.0f, -3.0f, 0.0f }, {1.0f, 0.0f, 0.0f}, 0, { 8.0f, 1.0f, 8.0f });

	Texture uvGrid = Texture("uvGrid.png");

	Shader geomShader = Shader("geom.vert","geom.frag");
	
	FreeCamera cam = FreeCamera(glm::vec3(0.0f, 0.0f, 2.0f), glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0.0f, 1.0f, 0.0f), 16.0f/9.0f);

	Mesh ScreenQuad = Mesh({
		{ glm::vec3(-1.0f ,-1.0f ,-1.0f), glm::vec3(), glm::vec2() },
		{ glm::vec3(1.0f ,-1.0f ,-1.0f), glm::vec3(), glm::vec2() },
		{ glm::vec3(1.0f , 1.0f ,-1.0f), glm::vec3(), glm::vec2() },
		{ glm::vec3(-1.0f , 1.0f ,-1.0f), glm::vec3(), glm::vec2() }
	}, 
		{ 0,1,2, 2,3,0 }
	);
	Shader litShader = Shader("lit.vert", "lit.frag");

	Texture gPosition = Texture(GL_RGBA16F, GL_FLOAT, 1920, 1080, NULL);
	Texture gNormal = Texture(GL_RGBA16F, GL_FLOAT, 1920, 1080, NULL);
	Texture gAlbedoSpec = Texture(GL_RGBA16F, GL_UNSIGNED_BYTE, 1920, 1080, NULL);
	Framebuffer gBuffer = Framebuffer();
	gBuffer.setTexture(GL_COLOR_ATTACHMENT0, gPosition.getTextureUnit());
	gBuffer.setTexture(GL_COLOR_ATTACHMENT1, gNormal.getTextureUnit());
	gBuffer.setTexture(GL_COLOR_ATTACHMENT2, gAlbedoSpec.getTextureUnit());
	unsigned int attachments[3] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };
	gBuffer.drawBuffers(3, attachments);
	Renderbuffer depthBuffer = Renderbuffer(GL_DEPTH_COMPONENT, 1920, 1080);
	gBuffer.attachRenderbuffer(depthBuffer.getRenderbuffer(), GL_DEPTH_ATTACHMENT);

	double mouseX, mouseY = -1.0f;
	glfwGetCursorPos(window, &mouseX, &mouseY);
	double oldTime = glfwGetTime();

	// Start main loop
	while (!glfwWindowShouldClose(window)) {
		// Handle events
		glfwPollEvents();
		if (resizeData.changed) {
			glViewport(0, 0, resizeData.width, resizeData.height);
			
			cam.aspectRatio = ((float)resizeData.width) / ((float)resizeData.height);
			cam.recalculateMatrix();
			
			gPosition.resize(resizeData.width, resizeData.height);
			gNormal.resize(resizeData.width, resizeData.height);
			gAlbedoSpec.resize(resizeData.width, resizeData.height);
			gBuffer.setTexture(GL_COLOR_ATTACHMENT0, gPosition.getTextureUnit());
			gBuffer.setTexture(GL_COLOR_ATTACHMENT1, gNormal.getTextureUnit());
			gBuffer.setTexture(GL_COLOR_ATTACHMENT2, gAlbedoSpec.getTextureUnit());
			depthBuffer.resize(resizeData.width, resizeData.height);
			
			resizeData.changed = false;
		}

		double newTime = glfwGetTime();
		float dt = (float)(newTime - oldTime);
		oldTime = newTime;
		
		double xpos, ypos;
		glfwGetCursorPos(window, &xpos, &ypos);
		if (!(io.WantCaptureMouse || io.WantCaptureKeyboard) && glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) {
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			cam.update(keys, (float)(xpos - mouseX), (float)(ypos - mouseY), dt);
		} else
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		mouseX = xpos;
		mouseY = ypos;

		b3World_Step(worldId, std::min(dt, 1.0f/60.0f), 4); // Maybe use fixed 1/60 instead of dt

		b3Vec3 position = b3Body_GetPosition(bodyId);
		cubeTransform.position = { position.x, position.y, position.z };
		if (keys[GLFW_KEY_SPACE])
			std::cout << "Cube pos: " << position.x << " " << position.y << " " << position.z << std::endl;
		float angleRad = 0.0f;
		b3Vec3 axis = b3GetAxisAngle(&angleRad, b3Body_GetRotation(bodyId));
		cubeTransform.rotationAngle = angleRad;
		cubeTransform.rotationAxis = { axis.x, axis.y, axis.z };
		cubeTransform.recalculateMatrix();

		// Start the Dear ImGui frame
		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();

		ImGui::Begin("Preformance");
		ImGui::Text("fps: %.3f", 1.0f / dt);
		ImGui::Text("dt: %.3fms", dt * 1000.0f);
		ImGui::End();

		// Start geomatry pass
		gBuffer.bind();
		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		geomShader.use();
		uvGrid.bind(0);
		geomShader.setInt("testImg", 0);
		geomShader.setMat4("camera", cam.matrix);

		geomShader.setMat4("transform", suzanneTransform.matrix);
		suzanne.render();

		geomShader.setMat4("transform", cubeTransform.matrix);
		cube.render();

		geomShader.setMat4("transform", groundTransform.matrix);
		cube.render();

		gBuffer.unbind();

		// Start lighting pass
		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		litShader.use();
		gPosition.bind(0);
		litShader.setInt("gPosition", 0);
		gNormal.bind(1);
		litShader.setInt("gNormal", 1);
		gAlbedoSpec.bind(2);
		litShader.setInt("gAlbedoSpec", 2);
		ScreenQuad.render();

		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		// Update screen
		glfwSwapBuffers(window);
	} 

	// Close the app
	b3DestroyWorld(worldId);
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}
