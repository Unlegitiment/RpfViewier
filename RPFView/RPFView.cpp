#include <iostream>
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <vector>
#include <unordered_map>
#include "thirdparty/zlib-1.3.1/zlib.h"

void PrintErr() {
    // Retrieve the system error message for the last-error code

    LPVOID lpMsgBuf;
    DWORD dw = GetLastError();

    if (FormatMessage(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
        FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL,
        dw,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPTSTR)&lpMsgBuf,
        0, NULL) == 0) {
        MessageBox(NULL, TEXT("FormatMessage failed"), TEXT("Error"), MB_OK);
        ExitProcess(dw);
    }

    printf("Failed: %ws\n", (wchar_t*)lpMsgBuf);
    LocalFree(lpMsgBuf);
}
namespace legit {
    //types.
    using Byte = unsigned char;
    using Word = unsigned short;
    using DWord = unsigned long;
    using QWord = unsigned long long;
}
/*
    Interesting side effect is that it advances the File Seeker as well. Weird Sideeffect to consider with ReadFile.
*/
template<typename T>
bool ReadBytesOfSize(HANDLE h, T& DataOutput) {
    DWORD totalRead = 0;
    while (totalRead < sizeof(T)) {
        DWORD readThisIter = 0;
        if (!ReadFile(h, ((char*)&DataOutput) + totalRead, sizeof(T) - totalRead, &readThisIter, NULL)) {
            return false;
        }
        totalRead += readThisIter;
    }
    return true;
}
bool ReadByteSequence(HANDLE h, legit::Byte* DataOutput, size_t BytesToRead) {
    DWORD totalRead = 0;
    while (totalRead < BytesToRead) {
        DWORD readThisIter = 0;
        if (!ReadFile(h, DataOutput, BytesToRead - totalRead, &readThisIter, NULL)) {
            return false;
        }
        totalRead += readThisIter;
    }
    return true;
}
void PrintDword(legit::DWord val) {
    printf("%c%c%c%c", (val & 0xff), (val >> 8) & 0xff, (val >> 16) & 0xff, (val >> 24) & 0xff);
}
namespace legit {
    using u0 = void;
    using u8 = unsigned char;
    using u16 = unsigned short;
    using u32 = unsigned long;
    using u64 = unsigned long long;
    using s8 = signed char;
    using s16 = signed short;
    using s32 = signed long;
    using s64 = signed long long;

    /*
        Specifically for integrals. Do not use for C++ based Objects.
        This is generally for Pointers FROM Microsoft Functions that would require a subsequent LocalFree call.
        This is much more to resolve lifetime ambiguity with return values from functions, because I lazy :3 lmao.
    */
    class sysLiveResource {
    public:
        sysLiveResource(u0* Block) : m_BlockPointer(Block) {

        }
        sysLiveResource(const sysLiveResource&) = delete;
        sysLiveResource& operator=(const sysLiveResource&) = delete;
        sysLiveResource& operator=(sysLiveResource&& mov) noexcept {
            if (this->m_BlockPointer) {
                LocalFree(m_BlockPointer);
            }
            this->m_BlockPointer = mov.m_BlockPointer; 
            mov.m_BlockPointer = 0;
            return *this;
        }
        u0* GetBlock() {
            return m_BlockPointer;
        }
        sysLiveResource(sysLiveResource&& mov) noexcept {
            this->m_BlockPointer = mov.m_BlockPointer;
            mov.m_BlockPointer = 0;
        }
        ~sysLiveResource() {
            LocalFree(m_BlockPointer);
        }
    private:
        u0* m_BlockPointer = 0;
    };


    //meh...
    class sysWindowsErrHandler {
    public:
        static DWord GetLastErr() {
            return GetLastError();
        }
        /*
            NON FREEING BLOCK!
        */
        static sysLiveResource GetLastErrorAsString(void(*FormatMsgFail)(DWord) = NULL) { // NON-REQ.
            LPVOID lpMsgBuf;
            DWORD dw = GetLastError();
            if (FormatMessage(
                FORMAT_MESSAGE_ALLOCATE_BUFFER |
                FORMAT_MESSAGE_FROM_SYSTEM |
                FORMAT_MESSAGE_IGNORE_INSERTS,
                NULL,
                dw,
                MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                (LPTSTR)&lpMsgBuf,
                0, NULL) == 0) {   
                if (FormatMsgFail) {
                    FormatMsgFail(dw);
                }
            }
            return sysLiveResource(lpMsgBuf);
        }
    private:

    };

    bool SetFilePointer(HANDLE handle, s64 PositionOperator, s64* m_CurrentPosition, DWord WithRespectToWhere) {
        return ::SetFilePointerEx(handle, *(LARGE_INTEGER*)&PositionOperator, (PLARGE_INTEGER)&m_CurrentPosition, WithRespectToWhere);
    }
    using fiSeekPosition = long long;
    class fiConstants {
    public:
        static constexpr DWord Beginning = FILE_BEGIN;
        static constexpr DWord CurrentPosition = FILE_CURRENT;
        static constexpr DWord End = FILE_END;
        static constexpr void* InvalidFilePointer = INVALID_HANDLE_VALUE;
    };
    class fiFile {
    public:
        fiFile(const char* Path) {  
            m_Handle = CreateFileA(Path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); // for now this is fine. I just need read operations on existing files. 
        }
        bool IsHandleValid() const {
            return m_Handle != fiConstants::InvalidFilePointer;
        }
        fiFile(const fiFile&) = delete;
        fiFile& operator=(const fiFile&) = delete;
        fiFile(fiFile&& Move) noexcept : m_Handle(Move.m_Handle), m_CurrentPosition(Move.m_CurrentPosition){
            Move.m_Handle = 0;
        }
        fiFile& operator=(fiFile&& Move) noexcept {
            if (this->m_Handle) { /*Handle cases where we have a live res.*/
                CloseHandle(this->m_Handle);
                m_Handle = 0;
            }
            this->m_Handle = Move.m_Handle;
            this->m_CurrentPosition = Move.m_CurrentPosition;
            return *this;
        }
        bool GetFileSize(legit::u64& OutSize) const { // On Unix based systems we might have to consider the file pointer. 
            return ::GetFileSizeEx(m_Handle, (PLARGE_INTEGER)OutSize); // shit cast.
        }
        bool MovePointerTo(fiSeekPosition PositionOperator, DWord WithRespectToWhere) {
            return ::SetFilePointerEx(m_Handle, *(LARGE_INTEGER*)&PositionOperator, (PLARGE_INTEGER)&m_CurrentPosition, WithRespectToWhere);
        }
        fiSeekPosition PositionOfPointer() const {
            return this->m_CurrentPosition;
        }
        bool ReadSync(Byte* Buffer, s32 BytesToRead) {
            DWord TotalAmountRead = 0;
            while (TotalAmountRead < BytesToRead) {
                DWord AmountReadThisTick = 0;
                if (!ReadFile(m_Handle, Buffer + TotalAmountRead, BytesToRead - TotalAmountRead, &AmountReadThisTick, NULL)) {
                    return false;
                }
                TotalAmountRead += AmountReadThisTick; 
                m_CurrentPosition += TotalAmountRead; // Do it work tho?
            }
            return true;
        }
        ~fiFile() {
            if (m_Handle) { CloseHandle(m_Handle); m_Handle = 0; }
        }
        void* GetHandle() const {
            return m_Handle;
        }
    private:
        fiSeekPosition m_CurrentPosition{};
        HANDLE m_Handle = 0;
    };
    class fiByteReader {
    public:
        explicit fiByteReader(fiFile& File) : m_File(File){};
        template<typename T> void ReadStructSync(T& Struct) {
            ReadBytesSync((unsigned char*)&Struct, sizeof(T));
        }
        void ReadBytesSync(legit::Byte* Buffer, s32 BytesToRead) {
            if (!m_File.ReadSync(Buffer, BytesToRead)) {
                printf("%ws", (wchar_t*)sysWindowsErrHandler::GetLastErrorAsString().GetBlock());
            }
        }
    private:
        fiFile& m_File;
    };
}

long long GetFirstCharOfNames(long long NumOfEntries) {
    return 2048 + (16 * NumOfEntries);
}
struct RPFHeader {
    signed long Version;
    signed long TOCSizeInBytes;
    signed long NumberOfEntries;
};
struct GenericEntry {
    unsigned long PackMeDaddy1; // upper 8 bytes are the uhh sigma mode entry type.
    unsigned long PackMeDaddy2;
    unsigned long PackMeDaddy3;
    unsigned long PackMeDaddy4; // Only applicable to FileEntries
};
struct RPFFileEntry {
    unsigned long NameOffset : 24;
    unsigned long EntryType : 8;
    unsigned long Offset;
    unsigned long Size;
    unsigned long UncompressedSize;
    bool IsCompressed() const {
        return UncompressedSize != Size;
    }
};

struct rpfEntry {
    unsigned long NameOffset : 24;
    unsigned long EntryType : 8;
    unsigned long OffsetOrTOCEntryIndex;
    unsigned long SizeOrCountOfEntries;
    unsigned long UncompressedSizeOrCountOfEntries;
    bool IsDirectory(int DirectDef = 128) const { // 128 specifically for Table Tennis likely different for other games. 
        return EntryType == DirectDef;
    }
    bool IsFile(int FileDef = 0) const {
        return EntryType == FileDef;
    }
};

class rpfPackNode {
public:
    friend class CRagePackFile; // so that I can access the m_Entry information.
    bool IsRoot() const {
        return m_pParent == nullptr;
    }
    bool IsChild() const {
        return m_pParent != nullptr;
    }
public:
    const rpfEntry& GetInformation() const {
        return this->m_Entry;
    }
    void AddChild(rpfPackNode* pNode) {
        this->m_Children.push_back(pNode);
    }
    void TransferOwnershipOfChild(rpfPackNode* pNode, int NodeIndex) {
        if (!pNode) {
            return;
        }
        pNode->AddChild(m_Children[NodeIndex]);
        m_Children.erase(m_Children.begin() + NodeIndex);
    }
    rpfPackNode* GetParent() {
        return this->m_pParent;
    }
    const std::vector<rpfPackNode*>& GetChildren() {
        return this->m_Children;
    }
    ~rpfPackNode() {
        for (auto& child : m_Children) {
            delete child;
        }
        m_Children.clear();
    }
private:
    rpfEntry m_Entry;
    rpfPackNode* m_pParent = nullptr;
    std::vector<rpfPackNode*> m_Children;
};
void PrintHeader(RPFHeader& Header) {
    PrintDword(Header.Version);
    printf(" File Details: %ld %ld\n", Header.TOCSizeInBytes, Header.NumberOfEntries);
}
class litString {
public:
    litString() = default;
    explicit litString(const std::string& Str) {
        this->Size = Str.size();
        Buffer = new char[Str.size() + 1];
        memcpy(Buffer, Str.data(), Str.size()); 
        Buffer[Str.size()] = '\0';
    }
    
    litString(const char*&& R_VALUE_STRING) { // should be a literal lmao. 
        auto res = strnlen_s(R_VALUE_STRING, 256);
        this->Size = res;
        Buffer = new char[res] {0};
        memcpy(Buffer, R_VALUE_STRING, res); // assuming lmao.
    }
    litString(const litString& copy) : Buffer(nullptr), Size(copy.Size){
        Buffer = new char[Size];
        memcpy(Buffer, copy.Buffer, Size);
    }
    litString(litString&& move) noexcept : Buffer(move.Buffer), Size(move.Size){
        move.Buffer = 0;
        move.Size = 0;
    }
    litString& operator=(litString&& move) noexcept {
        if (this->Buffer) {
            delete[] Buffer;
        }
        this->Size = move.Size;
        this->Buffer = move.Buffer;
        move.Buffer = 0;
        move.Size = 0;
        return *this;
    }
    litString& operator=(const litString& copy) {
        if (this->Buffer) {
            delete[] Buffer;
        }
        this->Size = copy.Size;
        Buffer = new char[Size];
        memcpy(this->Buffer, copy.Buffer, Size);
        return *this;
    }
    bool operator==(const litString& str) const {
        return strncmp(this->Buffer, str.Buffer, min(str.Size, this->Size)) == 0;
    }
    bool operator==(const std::string& str) const {
        return std::string(this->Buffer) == str;
    }
    unsigned long long GetSize() const {
        return this->Size;
    }
    constexpr const char* GetString() const {
        return this->Buffer;
    }
    ~litString() {
        delete[] Buffer;
        Buffer = 0;
    }
private:
    char* Buffer = 0;
    unsigned long long Size = 0;
};
class fiLocator {
public:
    fiLocator(const char* Basis) {
        int res = strnlen_s(Basis, 256); // MAX_PATH 256;
        std::string str{};
        for (int i = 0; i < res; i++) {
            char A = Basis[i];

            if (A == '/' || A == '\\') {
                m_StringArr.emplace_back(str);
                str.clear();
                continue; // skip character ??
            }
            str += A;
        }
        m_StringArr.emplace_back(str);
    }
    std::vector<litString>& Paths() {
        return this->m_StringArr;
    }
private:
    std::vector<litString> m_StringArr;
};
class rpfDataAction {
public:
    /*
        Does NOT create new threads or worker threads. (I am unfamiliar with the concept as of RIGHT now.
    */
    virtual legit::Byte* DecompressSync(legit::Byte* Compressed, const rpfEntry& ent) {
        if (!IsCompressed(ent)) return nullptr;
        legit::Byte* pUncompressed = new legit::Byte[ent.UncompressedSizeOrCountOfEntries];
        z_stream Stream{};
        Stream.next_in = Compressed;
        Stream.avail_in = ent.SizeOrCountOfEntries;
        Stream.next_out = pUncompressed;
        Stream.avail_out = ent.UncompressedSizeOrCountOfEntries;
        if (inflateInit2(&Stream, -MAX_WBITS) != Z_OK) {
            printf("Failed to init inflate!\n");
            return nullptr;
        }
        while (inflate(&Stream, Z_FINISH) != Z_STREAM_END) {

        }
        inflateEnd(&Stream);
        return pUncompressed;
    }
    virtual void Unencrypt(void) { // This is for later. 

    }
protected:
    bool IsCompressed(const rpfEntry& ent) {
        return ent.SizeOrCountOfEntries != ent.UncompressedSizeOrCountOfEntries;
    }
private:

};

class CRagePackFile {
public:
    static constexpr unsigned long MAGIC_VAL = 'RPF0';
    static constexpr unsigned long MAGIC_VAL_OTH = '0FPR';
    CRagePackFile(const char* FilePath) : m_File(FilePath), Root(){
        if (!m_File.IsHandleValid()) {
            legit::sysLiveResource buffer = legit::sysWindowsErrHandler::GetLastErrorAsString();
            printf("Operating Sys Fail. %ws", (wchar_t*)buffer.GetBlock());
            return;
        }
        unsigned long MagicValue = 0;
        legit::fiByteReader Reader{m_File};
        Reader.ReadBytesSync((legit::Byte*)&MagicValue, 4);
        if (MagicValue != MAGIC_VAL_OTH){
            printf("Header does not match compatible RPF Version: ");
            PrintDword(MagicValue);
            printf("\n");
            return;
        }
        m_File.MovePointerTo(0, legit::fiConstants::Beginning);
        m_Header = ReadHeader(false);
        PrintHeader(m_Header);

      std::vector<rpfEntry> Entries{};
        Entries.reserve(m_Header.NumberOfEntries);
        m_File.MovePointerTo(2048, legit::fiConstants::Beginning);
        for (int i = 0; i < m_Header.NumberOfEntries; i++) {
            rpfEntry Entry{};
            Reader.ReadStructSync(Entry);
            Entries.push_back(Entry);
        }
        BuildTree(Entries);
        Traverse(Root, 0); 

        auto res = GoToFile("./itz/itzdata.xml");
        if (!res) {
            printf("couldn't find xml\n");
            return;
        }
        printf("%s\n", GetName(res->GetInformation()).c_str());
        legit::Byte* pCompressed = new legit::Byte[res->GetInformation().SizeOrCountOfEntries]{0};
        m_File.MovePointerTo(res->GetInformation().OffsetOrTOCEntryIndex, legit::fiConstants::Beginning);
        m_File.ReadSync(pCompressed, res->GetInformation().SizeOrCountOfEntries);
        auto* Result = Decompress(pCompressed, res->GetInformation());
        if (Result) {
            for (int i = 0; i < res->GetInformation().UncompressedSizeOrCountOfEntries; i++) {
                printf("%c", Result[i]);
            }
        } else {
            for (int i = 0; i < res->GetInformation().SizeOrCountOfEntries; i++) {
                printf("%c", pCompressed[i]);
            }
        }
    }
    legit::Byte* Decompress(legit::Byte* pCompressed, const rpfEntry& ent) {
        rpfDataAction action{};
        return action.DecompressSync(pCompressed, ent);
    }

    void Traverse(rpfPackNode* pNode, int CurrentDirectory) {
        legit::fiByteReader Reader = legit::fiByteReader(m_File);
        for (const auto& Child : pNode->GetChildren()) {
            int Offset = GetNameStart() + Child->GetInformation().NameOffset;
            m_File.MovePointerTo(Offset, legit::fiConstants::Beginning);
            for (int i = 0; i < CurrentDirectory; i++) {
                printf("\t");
            }
            unsigned char Character;
            Reader.ReadBytesSync(&Character, 1);
            while (Character) {
                printf("%c", Character);
                Reader.ReadBytesSync(&Character, 1);
            }
            printf("\n");
            if (Child->GetInformation().IsDirectory()) {
                Traverse(Child, CurrentDirectory + 1);
            }
        }
    }
    rpfPackNode* GoToFile(const char* Path) { 
        fiLocator l = Path;
        for (auto& p : l.Paths()) {
            printf("%s\n", p.GetString());
        }

        return FindNode(Root, l, 0);
    }
    rpfPackNode* FindNode(rpfPackNode* pNode, fiLocator& li, int idx) {
        if (idx >= li.Paths().size()) return nullptr; // wouldn't exist in this directory anyways.
        auto a = GetName(pNode->GetInformation());
        printf("Searching %s\n", a.c_str());
        if (a == std::string((li.Paths().end() - 1)->GetString())) {
            return pNode;
        }
        for (const auto& child : pNode->GetChildren()) {
            auto res = FindNode(child, li, idx + 1);
            if (res) return res;
        }
        return nullptr;
    }
    std::string GetName(const rpfEntry& ent) {
        legit::fiByteReader Reader = legit::fiByteReader(m_File);
        int Offset = GetNameStart() + ent.NameOffset;
        m_File.MovePointerTo(Offset, legit::fiConstants::Beginning);
        std::string S;
        unsigned char Character;
        Reader.ReadBytesSync(&Character, 1);
        while (Character) {
            S += Character;
            Reader.ReadBytesSync(&Character, 1);
        }
        return S;
    }
    legit::u64 GetNameStart() const {
        return 2048 + (16 * m_Header.NumberOfEntries);
    }
    ~CRagePackFile() {
        delete Root;
    }
private:
    rpfPackNode* BuildNode(std::vector<rpfEntry>& Entries, int Index, rpfPackNode* pParentNode) {
        rpfEntry& entry = Entries[Index];
        rpfPackNode* pNode = new rpfPackNode();
        pNode->m_pParent = pParentNode;
        pNode->m_Entry = entry;
        if (!entry.IsDirectory()) {
            return pNode;
        }
        for (int i = 0; i < entry.SizeOrCountOfEntries; i++) {
            int ChildIndex = entry.OffsetOrTOCEntryIndex + i;
            rpfPackNode* child = BuildNode(Entries, ChildIndex, pNode);
            pNode->AddChild(child);
        }
        return pNode;
    }
    void BuildTree(std::vector<rpfEntry>& Entries) {
        Root = BuildNode(Entries, 0, nullptr);
    }
    RPFHeader ReadHeader(bool ResetPosition) {
        legit::fiByteReader Reader = legit::fiByteReader(m_File);
        RPFHeader header{};
        Reader.ReadStructSync(header);
        if (ResetPosition) {
            m_File.MovePointerTo(0, legit::fiConstants::Beginning);
        }
        return header;
    }
    rpfPackNode* Root;
    RPFHeader m_Header;
    legit::fiFile m_File;
};

RPFHeader ReadHeader(legit::fiFile& file, bool ResetPosition) {
    legit::fiByteReader Reader = legit::fiByteReader(file);
    RPFHeader header{};
    Reader.ReadStructSync(header);
    if (ResetPosition) {
        file.MovePointerTo(0, legit::fiConstants::Beginning);
    }
    return header;
}
void DumpSceneGraph(legit::fiFile& File, RPFHeader& Header) {
    using namespace legit;
    fiByteReader Reader{File};
    RPFFileEntry TargetData{};
    for (int i = 0; i < Header.NumberOfEntries; i++) {
        File.MovePointerTo(2048 + (sizeof(RPFFileEntry) * i), fiConstants::Beginning);
        RPFFileEntry Entry{};
        Reader.ReadStructSync(Entry);
        File.MovePointerTo(GetFirstCharOfNames(Header.NumberOfEntries) + Entry.NameOffset, fiConstants::Beginning);
        std::string Str{};
        char Character = 0;
        Reader.ReadStructSync(Character);
        while (Character) {
            Str += Character;
            Reader.ReadStructSync(Character);
        }
        if (Entry.EntryType != 0) {
            printf("Directory Found: %s Type: %d\n", Str.c_str(), Entry.EntryType);
        }
        if (Str == "scenegraph.xml") {
            printf("TargetFile Found. After %d iterations\n", i);
            TargetData = Entry;
            break; // we don't need to check beyond this.
        }
    }
    legit::Byte* pCompressed = new legit::Byte[TargetData.Size];
    File.MovePointerTo(TargetData.Offset, fiConstants::Beginning);
    Reader.ReadBytesSync(pCompressed, TargetData.Size);
    legit::Byte* pUncompressed = nullptr;
    if (TargetData.IsCompressed()) {
        pUncompressed = new legit::Byte[TargetData.UncompressedSize];
        z_stream Stream{};
        Stream.next_in = pCompressed;
        Stream.avail_in = TargetData.Size;
        Stream.next_out = pUncompressed;
        Stream.avail_out = TargetData.UncompressedSize;
        if (inflateInit2(&Stream, -MAX_WBITS) != Z_OK) {
            printf("Failed to init inflate!\n");
            return;
        }
        int ret = inflate(&Stream, Z_FINISH);
        inflateEnd(&Stream);
    }
    if (!pUncompressed && TargetData.IsCompressed()) { // we've hit a weird state where either z_lib hasn't finished or something fishy is going on with the Uncompressed's Memory. Thus we are just going to return.
        return;
    }
    for (int i = 0; i < TargetData.UncompressedSize; i++) {
        printf("%c", pUncompressed[i]);
    }
    delete[] pUncompressed;
    delete[] pCompressed;
}
int main() {
    using namespace legit;
    const char* PATH = "D:/xenia_canary/Games/Rockstar Games Presents Table Tennis (USA, Europe) (En,Fr,De,Es,It)/assets/assets.rpf";
/*    fiFile File = fiFile(PATH);
    if (!File.IsHandleValid()) {
        sysLiveResource res = sysWindowsErrHandler::GetLastErrorAsString();
        printf("Result: 0x%X String: %ws", sysWindowsErrHandler::GetLastErr(), res.GetBlock());
        return 1;
    }
    RPFHeader header = ReadHeader(File, true);
    PrintHeader(header);*/
    CRagePackFile Pack = CRagePackFile(PATH);
    //DumpSceneGraph(File, header);
    return 0;
}
int ommain()
{
    const char* PATH = "D:/xenia_canary/Games/Rockstar Games Presents Table Tennis (USA, Europe) (En,Fr,De,Es,It)/assets/assets.rpf";
    std::cout << PATH << "\n";
    HANDLE handle = CreateFileA(PATH, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    long long lpNewFilePointer = 0;
    legit::SetFilePointer(handle, 0, &lpNewFilePointer, FILE_END);
    long long FileSize = 0;
    if (!GetFileSizeEx(handle, (PLARGE_INTEGER)&FileSize)) { // as per standard with windows they don't deprecate for shit. or move to a legacy library. GetFileSize and GetFileSizeEx sum of the dumbest shit ever. 
        PrintErr();
    } // grrrrrrrrrr
    legit::SetFilePointer(handle, 0, &lpNewFilePointer, FILE_BEGIN); // pointer to beginning.
    RPFHeader Header{};
    if (!ReadBytesOfSize(handle, Header)) {
        PrintErr(); // GetLastError.
        return 1; // FAILED TO READ FILE OF SIZE! LAST ERROR PRINTED!;
    }
    if (Header.Version == '0FPR') {
        printf("%c%c%c%c\n", (Header.Version & 0xff), (Header.Version >> 8) & 0xff, (Header.Version >> 16) & 0xff, (Header.Version >> 24) & 0xff);
        printf("File Details: %ld %ld\n", Header.TOCSizeInBytes, Header.NumberOfEntries);
    } else {
        printf("Woopsies. Try to look at the byte order!");
    }

    legit::SetFilePointer(handle, 2048, &lpNewFilePointer, FILE_BEGIN);
    std::unordered_map<std::string, RPFFileEntry> Entries{};
    for (int i = 0; i < Header.NumberOfEntries; i++) {
        RPFFileEntry Entry{};
        if (!ReadBytesOfSize(handle, Entry)) {
            PrintErr();
            continue;
        }
        auto Position = GetFirstCharOfNames(Header.NumberOfEntries);
        Position += Entry.NameOffset;
        legit::SetFilePointer(handle, Position, NULL, FILE_BEGIN); // from the beginning.
        std::string str{};
        char current = 0;
        while (ReadBytesOfSize(handle, current) && current) {
            str += current;
        }
        printf("%s - NameOffset = %d; EntryType = %d; Offset = %d; Size = %d; UncompressedSize = %d; \n", str.c_str(), Entry.NameOffset, Entry.EntryType, Entry.Offset, Entry.Size, Entry.UncompressedSize);
        legit::SetFilePointer(handle, lpNewFilePointer + sizeof(RPFFileEntry), &lpNewFilePointer, FILE_BEGIN);
        Entries.insert({str, Entry});
    }
    RPFFileEntry* Target{};
    for (auto& [key, val] : Entries) {
        if (key == "paddle_usa.rpf") {
            Target = &val;
            break;
        }
    }
    if (!Target) {
        printf("couldn't find target");
        return 1;
    }
    long long CurrentPosition = 0;

    legit::Byte* CompressedBytes = new legit::Byte[Target->Size];
    legit::SetFilePointer(handle, Target->Offset, &CurrentPosition, FILE_BEGIN);
    if (!ReadByteSequence(handle, CompressedBytes, Target->Size)) {
        printf("Couldn't read full byte sequence.\n");
        return 2;
    }
    legit::Byte* UncompressedBytes = new legit::Byte[Target->UncompressedSize];
    if (Target->UncompressedSize != Target->Size) {
        z_stream Stream{};
        Stream.next_in = CompressedBytes;
        Stream.avail_in = Target->Size;
        Stream.next_out = UncompressedBytes;
        Stream.avail_out = Target->UncompressedSize;
        if (inflateInit2(&Stream, -MAX_WBITS) != Z_OK) {
            printf("Failed to init inflate!\n");
            return 3;
        }
        int ret = inflate(&Stream, Z_FINISH);
        inflateEnd(&Stream);
    }
    //PerformSecondRPFRead(CompressedBytes);
    CloseHandle(handle);
    return 0;
}
