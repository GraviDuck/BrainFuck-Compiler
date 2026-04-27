#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <stack>
#include <vector>
#include <filesystem>

#define MEMSIZE "30000"

using namespace std;
namespace fs = std::filesystem;

string cleanup(string source) {
    string clean;
    for (char c : source) {
        if (string("><+-.,[]").find(c) != string::npos) clean += c;
    }
    return clean;
}

struct Instruction {
    char name;
    int count;
    int bid; 
};

void buildInstructionList(vector<Instruction>& ilist, string source) {
    stack<int> bracketStack;
    int bracketIndex = 0;

    for (size_t i = 0; i < source.size(); i++) {
        char c = source[i];
        if (c == '+' || c == '-' || c == '>' || c == '<') {
            int count = 1;
            while (i + 1 < source.size() && source[i + 1] == c) {
                count++; i++;
            }
            ilist.push_back({c, count, 0});
        } else if (c == '[') {
            if (i + 2 < source.size() && (source[i+1] == '-' || source[i+1] == '+') && source[i+2] == ']') {
                ilist.push_back({'0', 1, 0});
                i += 2;
            } else {
                int id = bracketIndex++;
                bracketStack.push(id);
                ilist.push_back({c, 1, id});
            }
        } else if (c == ']') {
            if (bracketStack.empty()) { 
                cerr << "Error: Unbalanced brackets" << endl; 
                exit(1); 
            }
            ilist.push_back({c, 1, bracketStack.top()});
            bracketStack.pop();
        } else {
            ilist.push_back({c, 1, 0});
        }
    }
}

string buildAsm(const vector<Instruction>& program) {
    stringstream assem;

    #ifdef _WIN32
        assem << "%define ARG1 rcx\n%define SETUP_STACK sub rsp, 32\n%define CLEAN_STACK add rsp, 32\n";
        assem << "%macro SET_MEM 2\n  mov rcx, %1\n  xor rdx, rdx\n  mov r8, %2\n  call memset\n%endmacro\n";
    #else
        assem << "%define ARG1 rdi\n%define SETUP_STACK\n%define CLEAN_STACK\n";
        assem << "%macro SET_MEM 2\n  mov rdi, %1\n  xor rsi, rsi\n  mov rdx, %2\n  call memset\n%endmacro\n";
    #endif

    assem << "global main\nextern malloc, free, putchar, getchar, memset\n\nsection .text\nmain:\n";
    assem << "    push rbp\n    mov rbp, rsp\n    SETUP_STACK\n    push r12\n    push rbx\n";
    assem << "    mov ARG1, " << MEMSIZE << "\n    call malloc\n    mov rbx, rax\n";
    assem << "    SET_MEM rbx, " << MEMSIZE << "\n    xor r12, r12\n\n";

    for (const auto& inst : program) {
        switch (inst.name) {
            case '+': assem << "    add byte [rbx + r12], " << inst.count << "\n"; break;
            case '-': assem << "    sub byte [rbx + r12], " << inst.count << "\n"; break;
            case '>': assem << "    add r12, " << inst.count << "\n"; break;
            case '<': assem << "    sub r12, " << inst.count << "\n"; break;
            case '.': assem << "    movzx ARG1, byte [rbx + r12]\n    call putchar\n"; break;
            case ',': assem << "    call getchar\n    mov [rbx + r12], al\n"; break;
            case '0': assem << "    mov byte [rbx + r12], 0\n"; break; 
            case '[': assem << "l" << inst.bid << "s:\n    cmp byte [rbx + r12], 0\n    je l" << inst.bid << "e\n"; break;
            case ']': assem << "    jmp l" << inst.bid << "s\nl" << inst.bid << "e:\n"; break;
        }
    }

    assem << "\n    mov ARG1, rbx\n    call free\n    pop rbx\n    pop r12\n    CLEAN_STACK\n    pop rbp\n    ret\n";
    return assem.str();
}

int main(int argc, char** argv) {
    if (argc < 2) { 
        cerr << "Usage: brainfuck.exe input.bf [-o output.asm]" << endl; 
        return 1; 
    }
    
    string inputFile = argv[1];
    string outputFile = "";

    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "-o" && i + 1 < argc) {
            outputFile = argv[i + 1];
        }
    }

    if (outputFile == "") {
        fs::path p(inputFile);
        outputFile = p.stem().string() + ".asm";
    }

    ifstream f(inputFile);
    if (!f) { cerr << "Error: Could not open " << inputFile << endl; return 1; }
    
    stringstream ss;
    ss << f.rdbuf();
    string src = cleanup(ss.str());
    f.close();
    
    vector<Instruction> p;
    buildInstructionList(p, src);
    string result = buildAsm(p);

    ofstream outFile(outputFile, ios::out | ios::binary);
    if (outFile) {
        outFile.write(result.c_str(), result.size());
        outFile.close();
        cout << "ASM generated: " << outputFile << endl;
    } else {
        cerr << "Error: Could not create output file." << endl;
        return 1;
    }

    return 0;
}
