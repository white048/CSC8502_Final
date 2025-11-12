/*
Class:OGLRenderer
Author:Rich Davison	 <richard-gordon.davison@newcastle.ac.uk>
Description:Abstract base class for the graphics tutorials. Creates an OpenGL 
3.2 CORE PROFILE rendering context. Each lesson will create a renderer that 
inherits from this class - so all context creation is handled automatically,
but students still get to see HOW such a context is created.

-_-_-_-_-_-_-_,------,   
_-_-_-_-_-_-_-|   /\_/\   NYANYANYAN
-_-_-_-_-_-_-~|__( ^ .^) /
_-_-_-_-_-_-_-""  ""   

*/
#include "OGLRenderer.h"
#include "Shader.h"
#include <algorithm>
#include <iomanip>
#include <sstream>

using std::string;



static const float biasValues[16] = {
	0.5, 0.0, 0.0, 0.0,
	0.0, 0.5, 0.0, 0.0,
	0.0, 0.0, 0.5, 0.0,
	0.5, 0.5, 0.5, 1.0
};
static const Matrix4 biasMatrix(biasValues);

/*
Creates an OpenGL 3.2 CORE PROFILE rendering context. Sets itself
as the current renderer of the passed 'parent' Window. Not the best
way to do it - but it kept the Tutorial code down to a minimum!
*/
OGLRenderer::OGLRenderer(Window &window)	{
	std::cout << "[OGLRenderer] Constructor started\n";
	std::cout.flush();

	init					= false;
	HWND windowHandle = window.GetHandle();

	std::cout << "[OGLRenderer] Window handle obtained: " << windowHandle << "\n";
	std::cout.flush();

	// Did We Get A Device Context?
	if (!(deviceContext=GetDC(windowHandle)))		{
		std::cout << "OGLRenderer::OGLRenderer(): Failed to create window!\n";
		return;
	}

	std::cout << "[OGLRenderer] Device context created successfully\n";
	std::cout.flush();
	
	//A pixel format descriptor is a struct that tells the Windows OS what type of front / back buffers we want to create etc
	PIXELFORMATDESCRIPTOR pfd;
	memset(&pfd, 0, sizeof(PIXELFORMATDESCRIPTOR));

	pfd.nSize			= sizeof(PIXELFORMATDESCRIPTOR);
	pfd.nVersion		= 1; 
   	pfd.dwFlags			= PFD_DOUBLEBUFFER | PFD_SUPPORT_OPENGL | PFD_DRAW_TO_WINDOW;   //It must be double buffered, it must support OGL(!), and it must allow us to draw to it...
   	pfd.iPixelType		= PFD_TYPE_RGBA;	//We want our front / back buffer to have 4 channels!
   	pfd.cColorBits		= 32;				//4 channels of 8 bits each!
   	pfd.cDepthBits		= 24;				//24 bit depth buffer
	pfd.cStencilBits	= 8;				//plus an 8 bit stencil buffer
   	pfd.iLayerType		= PFD_MAIN_PLANE;

	GLuint		PixelFormat;
	if (!(PixelFormat=ChoosePixelFormat(deviceContext,&pfd)))		{	// Did Windows Find A Matching Pixel Format for our PFD?
		std::cout << "OGLRenderer::OGLRenderer(): Failed to choose a pixel format!\n";
		return;
	}

	if(!SetPixelFormat(deviceContext,PixelFormat,&pfd))			{		// Are We Able To Set The Pixel Format?
		std::cout << "OGLRenderer::OGLRenderer(): Failed to set a pixel format!\n";
		return;
	}

	std::cout << "[OGLRenderer] About to create temporary context\n";
	std::cout.flush();

	HGLRC		tempContext;		//We need a temporary OpenGL context to check for OpenGL 3.2 compatibility...stupid!!!
	if (!(tempContext=wglCreateContext(deviceContext)))				{	// Are We Able To get the temporary context?
		std::cout << "OGLRenderer::OGLRenderer(): Cannot create a temporary context!\n";
		wglDeleteContext(tempContext);
		return;
	}

	std::cout << "[OGLRenderer] Temporary context created, making it current\n";
	std::cout.flush();

	if(!wglMakeCurrent(deviceContext,tempContext))					{	// Try To Activate The Rendering Context
		std::cout << "OGLRenderer::OGLRenderer(): Cannot set temporary context!\n";
		wglDeleteContext(tempContext);
		return;
	}

	std::cout << "[OGLRenderer] Temporary context is now current\n";
	std::cout.flush();

	std::cout << "[OGLRenderer] About to initialize GLAD for temporary context\n";
	std::cout.flush();

	// Initialize GLAD to load OpenGL function pointers
	// This is required because glad.h redefines OpenGL functions as function pointers
	int gladVersion = gladLoadGL();

	std::cout << "[OGLRenderer] gladLoadGL returned: " << gladVersion << "\n";
	std::cout.flush();

	if (!gladVersion) {
		std::cout << "OGLRenderer::OGLRenderer(): Cannot initialise GLAD for temporary context!\n";
		wglDeleteContext(tempContext);
		return;
	}

	std::cout << "[OGLRenderer] GLAD initialized successfully, version: " << gladVersion << "\n";
	std::cout.flush();

	//Now we have a temporary context, we can find out if we support OGL 3.x
	const char* ver = (const char*)glGetString(GL_VERSION); // ver must equal "3.2.0" (or greater!)
	if (!ver) {
		std::cout << "OGLRenderer::OGLRenderer(): Failed to get OpenGL version string!\n";
		wglDeleteContext(tempContext);
		return;
	}
	int major = ver[0] - '0';		//casts the 'correct' major version integer from our version string
	int minor = ver[2] - '0';		//casts the 'correct' minor version integer from our version string

	std::cout << "OGLRenderer::OGLRenderer(): Maximum OGL version supported is " << major << "." << minor << "\n";

	if(major < 3) {					//Graphics hardware does not support OGL 3! Erk...
		std::cout << "OGLRenderer::OGLRenderer(): Device does not support OpenGL 3.x!\n";
		wglDeleteContext(tempContext);
		return;
	}

	if(major == 3 && minor < 2) {	//Graphics hardware does not support ENOUGH of OGL 3! Erk...
		std::cout << "OGLRenderer::OGLRenderer(): Device does not support OpenGL 3.2!\n";
		wglDeleteContext(tempContext);
		return;
	}
	//We do support OGL 3! Let's set it up...

	int attribs[] = {
        WGL_CONTEXT_MAJOR_VERSION_ARB, major,	//TODO: Maybe lock this to 3? We might actually get an OpenGL 4.x context...
        WGL_CONTEXT_MINOR_VERSION_ARB, minor, 
		WGL_CONTEXT_FLAGS_ARB, WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB 
#ifdef OPENGL_DEBUGGING 
		| WGL_CONTEXT_DEBUG_BIT_ARB
#endif		//No deprecated stuff!! DIE DIE DIE glBegin!!!!
		,WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,		//We want everything OpenGL 3.2 provides...
		0					//That's enough attributes...
    };

	//Everywhere else in the Renderers, we use function pointers provided by GLEW...but we can't initialise GLEW yet! So we have to use the 'Wiggle' API
	//to get a pointer to the function that will create our OpenGL 3.2 context...
	PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB = (PFNWGLCREATECONTEXTATTRIBSARBPROC) wglGetProcAddress("wglCreateContextAttribsARB");
	renderContext = wglCreateContextAttribsARB(deviceContext,0, attribs);

	// Check for the context, and try to make it the current rendering context
	if(!renderContext || !wglMakeCurrent(deviceContext,renderContext))		{			
		std::cout << "OGLRenderer::OGLRenderer(): Cannot set OpenGL 3 context!\n";	//It's all gone wrong!
		wglDeleteContext(renderContext);
		wglDeleteContext(tempContext);
		return;
	}

	wglDeleteContext(tempContext);	//We don't need the temporary context any more!

	//If we get this far, everything's going well!

#ifdef _DEBUG
	auto debugMessageCallback = reinterpret_cast<PFNGLDEBUGMESSAGECALLBACKPROC>(wglGetProcAddress("glDebugMessageCallback"));
	if (!debugMessageCallback) {
		debugMessageCallback = reinterpret_cast<PFNGLDEBUGMESSAGECALLBACKPROC>(wglGetProcAddress("glDebugMessageCallbackARB"));
	}
	auto debugMessageControl = reinterpret_cast<PFNGLDEBUGMESSAGECONTROLPROC>(wglGetProcAddress("glDebugMessageControl"));
	if (!debugMessageControl) {
		debugMessageControl = reinterpret_cast<PFNGLDEBUGMESSAGECONTROLPROC>(wglGetProcAddress("glDebugMessageControlARB"));
	}

	if (debugMessageCallback) {
		glEnable(GL_DEBUG_OUTPUT);
		glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
		debugMessageCallback(&OGLRenderer::DebugCallback, NULL);
		if (debugMessageControl) {
			debugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
		}
		std::cout << "[OGLRenderer] OpenGL debug output enabled." << std::endl;
	}
	else {
		std::cout << "[OGLRenderer] OpenGL debug output not available on this context." << std::endl;
	}
#endif

	glClearColor(0.2f,0.2f,0.2f,1.0f);			//When we clear the screen, we want it to be dark grey

	currentShader = 0;							//0 is the 'null' object name for skeletonShader programs...

	std::cout << "[TEX] Using STB-only texture path (SOIL removed)" << std::endl;

	CheckAndLogGLErrors("OGLRenderer::OGLRenderer - post context initialisation");

	// NOTE: SetRenderer is now called manually in main.cpp after GLAD initialization
	// window.SetRenderer(this);					//Tell our window about the new renderer! (Which will in turn resize the renderer window to fit...)
	init = true;
}

/*
Destructor. Deletes the default skeletonShader, and the OpenGL rendering context.
*/
OGLRenderer::~OGLRenderer(void)	{
	CheckAndLogGLErrors("OGLRenderer::~OGLRenderer - before context delete");
	wglDeleteContext(renderContext);
}

/*
Returns TRUE if everything in the constructor has gone to plan.
Check this to end the application if necessary...
*/
bool OGLRenderer::HasInitialised() const{
	return init;
}

/*
Resizes the rendering area. Should only be called by the Window class!
Does lower bounds checking on input values, so should be reasonably safe
to call.
*/
void OGLRenderer::Resize(int x, int y)	{
	width	= std::max(x,1);	
	height	= std::max(y,1);
	glViewport(0,0,width,height);
	CheckAndLogGLErrors("OGLRenderer::Resize");
}

/*
Swaps the buffers, ready for the next frame's rendering. Should be called
every frame, at the end of RenderScene(), or whereever appropriate for
your application.
*/
void OGLRenderer::SwapBuffers() {
	//We call the windows OS SwapBuffers on win32. Wrapping it in this 
	//function keeps all the tutorial code 100% cross-platform (kinda).
	::SwapBuffers(deviceContext);
}
/*
Used by some later tutorials when we want to have framerate-independent
updates on certain datatypes. Really, OGLRenderer should have its own
timer, so it can just sit and look after itself (potentially even in
another thread...), but it's fine for the tutorials.

STUDENTS: Don't put your entity update routine in this, or anything like
that - it's just asking for trouble! Strictly speaking, even the camera
shouldn't be in here...(I'm lazy)
*/
void OGLRenderer::UpdateScene(float msec)	{

}

/*
Updates the uniform matrices of the current skeletonShader. Assumes that
the skeletonShader has uniform matrices called modelMatrix, viewMatrix,
projMatrix, and textureMatrix. Updates them with the relevant
matrix data. Sanity checks currentShader, so is always safe to
call.
*/
void OGLRenderer::UpdateShaderMatrices()	{
	if(currentShader) {
		glUniformMatrix4fv(glGetUniformLocation(currentShader->GetProgram(), "modelMatrix")   ,	1,false, modelMatrix.values);
		glUniformMatrix4fv(glGetUniformLocation(currentShader->GetProgram(), "viewMatrix")    ,	1,false, viewMatrix.values);
		glUniformMatrix4fv(glGetUniformLocation(currentShader->GetProgram(), "projMatrix")    ,	1,false, projMatrix.values);
		glUniformMatrix4fv(glGetUniformLocation(currentShader->GetProgram(), "textureMatrix") , 1,false, textureMatrix.values);
		glUniformMatrix4fv(glGetUniformLocation(currentShader->GetProgram(), "shadowMatrix")  , 1,false, shadowMatrix.values);
	}
}

void OGLRenderer::BindShader(Shader*s) {
	currentShader = s;
	glUseProgram(s->GetProgram());
}

void OGLRenderer::CheckAndLogGLErrors(const std::string& stage) {
	GLenum error = GL_NO_ERROR;
	bool hadError = false;
	while ((error = glGetError()) != GL_NO_ERROR) {
		hadError = true;
		std::ostringstream oss;
		oss << "[OpenGL] Stage=" << stage << " code=0x" << std::hex << std::uppercase << error
			<< " (" << GLErrorToString(error) << ")";
		std::cout << oss.str() << std::endl;
	}
	if (!hadError) {
		std::cout << "[OpenGL] Stage=" << stage << " code=GL_NO_ERROR" << std::endl;
	}
}

const char* OGLRenderer::GLErrorToString(GLenum errorCode) {
	switch (errorCode) {
	case GL_NO_ERROR:
		return "GL_NO_ERROR";
	case GL_INVALID_ENUM:
		return "GL_INVALID_ENUM";
	case GL_INVALID_VALUE:
		return "GL_INVALID_VALUE";
	case GL_INVALID_OPERATION:
		return "GL_INVALID_OPERATION";
	case GL_INVALID_FRAMEBUFFER_OPERATION:
		return "GL_INVALID_FRAMEBUFFER_OPERATION";
	case GL_OUT_OF_MEMORY:
		return "GL_OUT_OF_MEMORY";
	default:
		return "Unknown";
	}
}

#ifdef _DEBUG
void CALLBACK OGLRenderer::DebugCallback(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* userParam)   {
        auto SourceToString = [](GLenum src) {
                switch (src) {
                case GL_DEBUG_SOURCE_API_ARB: return "API";
                case GL_DEBUG_SOURCE_WINDOW_SYSTEM_ARB: return "WindowSystem";
                case GL_DEBUG_SOURCE_SHADER_COMPILER_ARB: return "ShaderCompiler";
                case GL_DEBUG_SOURCE_THIRD_PARTY_ARB: return "ThirdParty";
                case GL_DEBUG_SOURCE_APPLICATION_ARB: return "Application";
                case GL_DEBUG_SOURCE_OTHER_ARB: return "Other";
                default: return "Unknown";
                }
        };
        auto TypeToString = [](GLenum t) {
                switch (t) {
                case GL_DEBUG_TYPE_ERROR_ARB: return "Error";
                case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR_ARB: return "Deprecated";
                case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR_ARB: return "Undefined";
                case GL_DEBUG_TYPE_PORTABILITY_ARB: return "Portability";
                case GL_DEBUG_TYPE_PERFORMANCE_ARB: return "Performance";
                case GL_DEBUG_TYPE_OTHER_ARB: return "Other";
                default: return "Unknown";
                }
        };
        auto SeverityToString = [](GLenum s) {
                switch (s) {
                case GL_DEBUG_SEVERITY_HIGH_ARB: return "HIGH";
                case GL_DEBUG_SEVERITY_MEDIUM_ARB: return "MEDIUM";
                case GL_DEBUG_SEVERITY_LOW_ARB: return "LOW";
                default: return "UNKNOWN";
                }
        };
        std::ostringstream oss;
        oss << "[OpenGL Debug] id=" << id
            << " severity=" << SeverityToString(severity) << "(0x" << std::hex << severity << ")"
            << " type=" << TypeToString(type) << "(0x" << std::hex << type << ")"
            << " source=" << SourceToString(source) << "(0x" << std::hex << source << ")"
            << " message=" << message;
        oss << std::dec;
        std::cout << oss.str() << std::endl;
}
#endif




