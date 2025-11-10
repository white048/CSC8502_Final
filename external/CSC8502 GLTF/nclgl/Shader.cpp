#include "Shader.h"
#include "Mesh.h"
#include <filesystem>
#include <iostream>
#include <set>
#include <system_error>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#else
#include <limits.h>
#include <unistd.h>
#endif

using std::string;
using std::cout;
using std::ifstream;

vector<Shader*> Shader::allShaders;


namespace {
namespace fs = std::filesystem;

fs::path MakeAbsoluteSafe(const fs::path& p) {
    std::error_code ec;
    fs::path absolute = fs::weakly_canonical(p, ec);
    if (ec) {
        absolute = fs::absolute(p, ec);
        if (ec) {
            absolute = p;
        }
    }
    return absolute;
}

fs::path GetExecutableDirectory() {
#ifdef _WIN32
    wchar_t buffer[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, buffer, MAX_PATH);
    if (length > 0) {
        return fs::path(buffer).parent_path();
    }
#else
    char buffer[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer));
    if (length > 0) {
        return fs::path(std::string(buffer, static_cast<size_t>(length))).parent_path();
    }
#endif
    return {};
}

std::vector<fs::path> BuildShaderSearchList(const std::string& filename) {
    std::vector<fs::path> result;
    auto appendUnique = [&result](const fs::path& candidate) {
        if (candidate.empty()) {
            return;
        }
        const fs::path absoluteCandidate = MakeAbsoluteSafe(candidate);
        for (const auto& existing : result) {
            if (MakeAbsoluteSafe(existing) == absoluteCandidate) {
                return;
            }
        }
        result.push_back(candidate);
    };

    const fs::path shaderDirMacro = fs::path(SHADERDIR);
    appendUnique(shaderDirMacro / filename);

    const fs::path cwd = fs::current_path();
    appendUnique(cwd / filename);
    appendUnique(cwd / "assets" / "shaders" / filename);

    const fs::path exeDir = GetExecutableDirectory();
    appendUnique(exeDir / filename);
    appendUnique(exeDir / "assets" / "shaders" / filename);
    appendUnique(exeDir.parent_path() / "assets" / "shaders" / filename);

    return result;
}
}


GLuint shaderTypes[SHADER_MAX] = {
	GL_VERTEX_SHADER,
	GL_FRAGMENT_SHADER,
	GL_GEOMETRY_SHADER,
	GL_TESS_CONTROL_SHADER,
	GL_TESS_EVALUATION_SHADER
};

string ShaderNames[SHADER_MAX] = {
	"Vertex",
	"Fragment",
	"Geometry",
	"Tess. Control",
	"Tess. Eval"
};

Shader::Shader(const string& vertex, const string& fragment, const string& geometry, const string& domain, const string& hull)	{
	shaderFiles[SHADER_VERTEX]		= vertex;
	shaderFiles[SHADER_FRAGMENT]	= fragment;
	shaderFiles[SHADER_GEOMETRY]	= geometry;
	shaderFiles[SHADER_DOMAIN]		= domain;
	shaderFiles[SHADER_HULL]		= hull;

	Reload(false);
	allShaders.emplace_back(this);
}

Shader::~Shader(void)	{
	DeleteIDs();
}

void	Shader::Reload(bool deleteOld) {
	if(deleteOld) {
		DeleteIDs();
	}

	programID		= glCreateProgram();

	for (int i = 0; i < SHADER_MAX; ++i) {
		if (!shaderFiles[i].empty()) {
			GenerateShaderObject(i);
		}
		else {
			objectIDs[i]	= 0;
			shaderValid[i]	= 0;
		}
	}
	SetDefaultAttributes();
	LinkProgram();
	PrintLinkLog(programID);
}

bool	Shader::LoadShaderFile(const string& filename, string &into)	{
	cout << "[ShaderLoader] Requested: " << filename << "\n";
	const std::filesystem::path cwd = std::filesystem::current_path();
	cout << "[ShaderLoader] Current working directory: " << MakeAbsoluteSafe(cwd) << "\n";
	const std::filesystem::path exeDir = GetExecutableDirectory();
	if (!exeDir.empty()) {
		cout << "[ShaderLoader] Executable directory: " << MakeAbsoluteSafe(exeDir) << "\n";
	}
	else {
		cout << "[ShaderLoader] Executable directory: (unavailable)\n";
	}
	cout << "[ShaderLoader] Macro SHADERDIR: " << std::filesystem::path(SHADERDIR) << "\n";

	const auto candidates = BuildShaderSearchList(filename);
	std::filesystem::path resolved;
	for (const auto& candidate : candidates) {
		const std::filesystem::path absoluteCandidate = MakeAbsoluteSafe(candidate);
		const bool exists = std::filesystem::exists(absoluteCandidate);
		cout << "[ShaderLoader] Probe => " << absoluteCandidate << " | exists=" << (exists ? "YES" : "NO") << "\n";
		if (exists && resolved.empty()) {
			resolved = absoluteCandidate;
		}
	}

	if (resolved.empty()) {
		cout << "[ShaderLoader] ERROR: Failed to locate shader file after probing candidates.\n";
		return false;
	}

	cout << "[ShaderLoader] Using resolved path: " << resolved << "\n";

	ifstream	file(resolved);
	if(!file.is_open()){
		cout << "[ShaderLoader] ERROR: Resolved file exists but could not be opened!\n";
		return false;
	}

	string		textLine;
	into.clear();
	int lineNum = 1;
	while(std::getline(file,textLine)){
		textLine += "\n";
		into += textLine;
		cout << "(" << lineNum << ") :" << textLine;
		++lineNum;
	}
	cout << "\n[ShaderLoader] Loaded shader text!\n\n";
	return true;
}

void	Shader::GenerateShaderObject(unsigned int i)	{
	cout << "Compiling Shader...\n";

	string shaderText;
	if(!LoadShaderFile(shaderFiles[i],shaderText)) {
		cout << "Loading failed!\n";
		shaderValid[i] = false;
		return;
	}

	objectIDs[i] = glCreateShader(shaderTypes[i]);

	const char *chars	= shaderText.c_str();
	int textLength		= (int)shaderText.length();
	glShaderSource(objectIDs[i], 1, &chars, &textLength);
	glCompileShader(objectIDs[i]);

	glGetShaderiv(objectIDs[i], GL_COMPILE_STATUS, &shaderValid[i]);

	if (!shaderValid[i]) {
		cout << "Compiling failed!\n";
		PrintCompileLog(objectIDs[i]);
	}
	else {
		cout << "Compiling success!\n\n";
	}

	glObjectLabel(GL_SHADER, objectIDs[i], -1, shaderFiles[i].c_str());
	glAttachShader(programID, objectIDs[i]);
}

void Shader::LinkProgram()	{
	glLinkProgram(programID);
	glGetProgramiv(programID, GL_LINK_STATUS, &programValid);
}

void	Shader::SetDefaultAttributes()	{
	glBindAttribLocation(programID, VERTEX_BUFFER,  "position");
	glBindAttribLocation(programID, COLOUR_BUFFER,  "colour");
	glBindAttribLocation(programID, NORMAL_BUFFER,  "normal");
	glBindAttribLocation(programID, TANGENT_BUFFER, "tangent");
	glBindAttribLocation(programID, TEXTURE_BUFFER, "texCoord");

	glBindAttribLocation(programID, WEIGHTVALUE_BUFFER, "jointWeights");
	glBindAttribLocation(programID, WEIGHTINDEX_BUFFER, "jointIndices");
}

void	Shader::DeleteIDs() {
	if (!programID) {
		return;
	}
	for (int i = 0; i < SHADER_MAX; ++i) {
		if (objectIDs[i]) {
			glDetachShader(programID, objectIDs[i]);
			glDeleteShader(objectIDs[i]);
		}
	}
	glDeleteProgram(programID);
	programID = 0;
}

void	Shader::PrintCompileLog(GLuint object) {
	int logLength = 0;
	glGetShaderiv(object, GL_INFO_LOG_LENGTH, &logLength);
	if (logLength) {
		char* tempData = new char[logLength];
		glGetShaderInfoLog(object, logLength, NULL, tempData);
		std::cout << "Compile Log:\n" << tempData << std::endl;
		delete[] tempData;
	}
}

void	Shader::PrintLinkLog(GLuint program) {
	int logLength = 0;
	glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);

	if (logLength) {
		char* tempData = new char[logLength];
		glGetProgramInfoLog(program, logLength, NULL, tempData);
		std::cout << "Link Log:\n" << tempData << std::endl;
		delete[] tempData;
	}
}

void Shader::ReloadAllShaders() {
	for (auto& i : allShaders) {
		i->Reload();
	}
}