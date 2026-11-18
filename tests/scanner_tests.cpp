#include <cydsize/scanner.hpp>
#include <nlohmann/json.hpp>
#include <windows.h>
#include <winioctl.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <numeric>
#include <algorithm>
#include <cstdlib>
#include <new>

// One-shot fault in a large vector growth, armed only for the allocation regression.
static std::atomic_size_t fail_allocation_at{0};
void* operator new(std::size_t size) {
    auto threshold = fail_allocation_at.load(std::memory_order_relaxed);
    if (threshold && size >= threshold && fail_allocation_at.compare_exchange_strong(threshold, 0))
        throw std::bad_alloc();
    if (void* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

using namespace cydsize;
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
struct Fixture {
    std::filesystem::path base;
    Fixture() {
        base=std::filesystem::temp_directory_path()/(L"cydsize-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
        require(std::filesystem::create_directory(base),"Cannot create isolated test directory");
    }
    ~Fixture() { std::error_code error; std::filesystem::remove_all(base,error); }
};
void write_file(const std::filesystem::path& path,std::size_t size) { std::ofstream file(path,std::ios::binary);file<<std::string(size,'x');require(bool(file),"Cannot write fixture"); }
int main() {
    try {
        Fixture fixture;const auto root=fixture.base/L"input";std::filesystem::create_directory(root);
        std::filesystem::create_directory(root/L"Videos");std::filesystem::create_directory(root/L"Empty");
        std::filesystem::create_directory(root/L"Projets été 日本語");
        write_file(root/L"a.TXT",17);write_file(root/L"Videos"/L"b.bin",2048);
        write_file(root/L"Projets été 日本語"/L"résumé.txt",33);write_file(root/L"=formula.csv",2);
        const auto large=root/L"large.sparse";
        HANDLE file=CreateFileW(large.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        require(file!=INVALID_HANDLE_VALUE,"Cannot create sparse fixture");DWORD returned=0;
        const bool sparse=DeviceIoControl(file,FSCTL_SET_SPARSE,nullptr,0,nullptr,0,&returned,nullptr)!=0;
        LARGE_INTEGER length{};length.QuadPart=sparse?(5LL<<30)+7:7;
        const bool sized=SetFilePointerEx(file,length,nullptr,FILE_BEGIN)&&SetEndOfFile(file);CloseHandle(file);require(sized,"Cannot size fixture");
        const auto expected_bytes=17+2048+33+2+static_cast<std::uint64_t>(length.QuadPart);
        const bool linked=CreateSymbolicLinkW((root/L"loop").c_str(),root.c_str(),SYMBOLIC_LINK_FLAG_DIRECTORY|SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)!=0;
        WIN32_FILE_ATTRIBUTE_DATA metadata{};
        require(GetFileAttributesExW((root/L"a.TXT").c_str(), GetFileExInfoStandard, &metadata), "Cannot read fixture timestamp");
        const auto exact_time = (std::uint64_t(metadata.ftLastWriteTime.dwHighDateTime) << 32) | metadata.ftLastWriteTime.dwLowDateTime;
        for(bool bulk:{false,true})for(unsigned threads:{1u,2u,8u}){
            ScanOptions options{threads,10000};options.bulk_directory_reads=bulk;
            Scanner scanner;scanner.start(root,options);scanner.wait();const auto result=scanner.snapshot();
            require(result.state==ScanState::completed,"Scan must complete");require(!result.partial(),"Complete fixture must not be partial");
            require(result.worker_threads==threads,"Explicit thread counts must be preserved");
            require(result.nodes[0].bytes==expected_bytes,"64-bit byte sum mismatch");require(result.nodes[0].files==5,"File count mismatch");
            require(result.nodes[0].folders==3,"Folder count mismatch");require(result.skipped_links==(linked?1u:0u),"Links must not be traversed");
            require(result.extensions.at(".txt").bytes==50,"Extension normalization mismatch");
            const auto timed = std::find_if(result.nodes.begin(), result.nodes.end(), [](const auto& node) { return node.name == "a.TXT"; });
            require(timed != result.nodes.end() && timed->modified_filetime == exact_time, "Native last-write precision must be retained by both readers");
            for(NodeId id=1;id<result.nodes.size();++id){require(result.nodes[id].parent<id,"Parent IDs must precede children");require(std::filesystem::exists(result.path(id)),"Unicode path reconstruction failed");}
            auto top=largest_files(result,1);require(top.size()==1&&result.nodes[top[0]].bytes==static_cast<std::uint64_t>(length.QuadPart),"Largest file mismatch");
            const auto json_path=fixture.base/L"report.json";write_json(result,json_path,10);std::ifstream input(json_path);auto json=nlohmann::json::parse(input);
            require(json["totalBytes"]==expected_bytes&&json["sizeKind"]=="logical","JSON totals mismatch");
            require(json["maxNodes"]==10000,"JSON must report the effective node limit");
            require(json["children"].size()==result.nodes[0].children.size(),"JSON child count mismatch");
            const auto csv=fixture.base/L"report.csv";write_csv(result,csv);std::ifstream csv_file(csv,std::ios::binary);std::string text((std::istreambuf_iterator<char>(csv_file)),{});
            require(text.find("résumé.txt")!=std::string::npos,"CSV must preserve Unicode");
            require(largest_files(result,1000).size()==5,"Largest files must support limits above heap size");
        }
        Scanner limited;limited.start(root,{2,1});limited.wait();auto partial=limited.snapshot();
        require(partial.state==ScanState::limited&&partial.partial()&&partial.nodes.size()==1,"Node limit must produce explicit partial results");
        Scanner empty;empty.start(root/L"Empty");empty.wait();require(empty.snapshot().nodes[0].bytes==0,"Empty directory size must be zero");
        ScanOptions automatic;automatic.automatic_threads=true;Scanner automatic_scan;automatic_scan.start(root,automatic);automatic_scan.wait();
        const auto automatic_result=automatic_scan.snapshot();require(automatic_result.worker_threads>=1&&automatic_result.worker_threads<=8,"Automatic thread count must be bounded");
        require(automatic_result.nodes[0].bytes==expected_bytes,"Automatic concurrency must preserve exact totals");
        bool rejected=false;try{empty.start(root/L"a.TXT");}catch(const std::exception&){rejected=true;}require(rejected,"Files cannot be scan roots");
        rejected=false;try{empty.start(root,{0,100});}catch(const std::exception&){rejected=true;}require(rejected,"Invalid thread count must be rejected");
        rejected=false;try{empty.start(root/L"missing");}catch(const std::exception&){rejected=true;}require(rejected,"Missing roots must be rejected");
        const auto hardlinks=fixture.base/L"hardlinks";std::filesystem::create_directory(hardlinks);write_file(hardlinks/L"one.dat",99);
        require(CreateHardLinkW((hardlinks/L"two.dat").c_str(),(hardlinks/L"one.dat").c_str(),nullptr)!=0,"Cannot create hard-link fixture");
        Scanner hardlink_scan;hardlink_scan.start(hardlinks);hardlink_scan.wait();require(hardlink_scan.snapshot().nodes[0].bytes==198,"Hard links must be counted per entry");
        const auto malformed=fixture.base/L"malformed";std::filesystem::create_directory(malformed);
        std::wstring invalid_name=L"entry-";invalid_name+=static_cast<wchar_t>(0xD800);invalid_name+=L".txt";
        std::wstring invalid_folder=L"folder-";invalid_folder+=static_cast<wchar_t>(0xDC00);
        const auto valid_name=malformed/L"entry-\uFFFD.txt";
        write_file(valid_name,31);write_file(malformed/invalid_name,19);
        require(CreateDirectoryW((malformed/invalid_folder).c_str(),nullptr)!=0,"Cannot create malformed UTF-16 folder fixture");
        rejected = false;
        try { empty.start(malformed / invalid_folder); } catch (const std::exception&) { rejected = true; }
        require(rejected && !empty.running() && empty.snapshot().state == ScanState::completed && empty.snapshot().root == root/L"Empty",
                "An invalid root must preserve the last scan and leave the scanner usable");
        std::filesystem::create_directory(malformed/L"folder-\U0001F4BE");
        write_file(malformed/L"folder-\U0001F4BE"/L"valid.txt",7);
        for(bool bulk:{false,true})for(unsigned threads:{1u,8u}){
            ScanOptions options{threads,10000};options.bulk_directory_reads=bulk;
            Scanner scanner;scanner.start(malformed,options);scanner.wait();const auto result=scanner.snapshot();
            require(result.state==ScanState::completed&&result.partial(),"Malformed UTF-16 must produce a completed partial scan");
            require(result.issue_count==2&&result.issues.size()==2,"Malformed names must be reported individually");
            require(result.nodes[0].bytes==38&&result.nodes[0].files==2&&result.nodes[0].folders==1,"Valid entries after malformed names must still be scanned");
            require(!result.nodes[0].inaccessible&&result.nodes.size()==4,"Malformed entries must not turn into selectable replacement paths");
            for(const auto& issue:result.issues)require(issue.code==ERROR_NO_UNICODE_TRANSLATION,"Malformed names must have the Unicode error code");
            for(NodeId id=1;id<result.nodes.size();++id)require(std::filesystem::exists(result.path(id)),"Retained Unicode paths must remain exact");
            const auto json=nlohmann::json::parse(summary_json(result));
            require(json.at("partial")==true&&json.at("totalBytes")==38,"Partial Unicode report must be valid UTF-8 JSON");
            const auto csv=fixture.base/L"unicode.csv";write_csv(result,csv);
        }
        const auto only_invalid=fixture.base/L"only-invalid";std::filesystem::create_directory(only_invalid);
        write_file(only_invalid/invalid_name,1);
        Scanner invalid_scan;invalid_scan.start(only_invalid);invalid_scan.wait();const auto invalid_result=invalid_scan.snapshot();
        require(invalid_result.state==ScanState::completed&&invalid_result.issue_count==1&&invalid_result.nodes.size()==1,"A malformed-only folder must complete with an explicit issue");
        const auto many=fixture.base/L"many";std::filesystem::create_directory(many);
        for(int i=0;i<2500;++i)write_file(many/(std::to_wstring(i)+L".dat"),static_cast<std::size_t>(i));
        Scanner cancel;cancel.start(many,{1,10000});cancel.cancel();cancel.wait();require(cancel.snapshot().state==ScanState::cancelled,"Cancellation must reach a terminal cancelled state");
        cancel.start(many,{4,10000});while(cancel.running())cancel.visit([](const ScanResult&r){
            std::uint64_t bytes=0;for(const auto&e:r.extensions)bytes+=e.second.bytes;require(bytes==r.nodes[0].bytes,"Progress snapshots must be internally consistent");
        });cancel.wait();require(cancel.snapshot().nodes[0].bytes==3123750,"Parallel scan totals mismatch");
        require(cancel.wait_for(std::chrono::milliseconds(0)), "Timed wait must observe completion without polling");
        const auto many_result = cancel.snapshot();
        auto reference = many_result.nodes[0].children;
        std::sort(reference.begin(), reference.end(), [&](NodeId a, NodeId b) { return many_result.nodes[a].bytes > many_result.nodes[b].bytes; });
        const auto ranked = largest_files(many_result, 201);
        require(ranked.size() == 201 && std::equal(ranked.begin(), ranked.end(), reference.begin()), "Ranking across the heap boundary must match a full sort");
        auto ties = many_result;
        for (auto& node : ties.nodes) node.bytes = 1;
        const auto equal_sizes = largest_files(ties, 201);
        for (std::size_t i = 0; i < equal_sizes.size(); ++i) require(equal_sizes[i] == i+1, "Equal sizes must retain the lowest node ids");
        require(largest_files(ties, 0).empty(), "A zero limit must return an empty ranking");
        Scanner failed;
        fail_allocation_at = 2000 * sizeof(Node);
        failed.start(many, {1, 10000});
        failed.wait();
        require(fail_allocation_at.exchange(0) == 0, "The injected allocation failure must occur");
        const auto recovered = failed.snapshot();
        require(recovered.state == ScanState::failed && recovered.issue_count > 0 && recovered.nodes.size() > 1,
                "Allocation failure must keep the committed batch and publish a failed state");
        require(recovered.nodes[0].children.size() + 1 == recovered.nodes.size(), "A partial tree must contain exactly its committed child ids");
        for (auto child : recovered.nodes[0].children) require(child < recovered.nodes.size(), "A child must reference a retained node");
        require(recovered.nodes[0].bytes == recovered.extensions.at(".dat").bytes &&
                recovered.nodes[0].files == recovered.nodes.size()-1, "Counters must cover all and only retained files");
        require(nlohmann::json::parse(summary_json(recovered))["state"] == "failed", "A failed scan must remain exportable");
        Scanner batch_limit;batch_limit.start(many,{8,1500});batch_limit.wait();const auto capped=batch_limit.snapshot();
        require(capped.state==ScanState::limited&&capped.nodes.size()==1500&&capped.nodes[0].files==1499,"Limits across directory buffers must retain the exact entry budget");
        require(capped.nodes[0].bytes==capped.extensions.at(".dat").bytes,"Limited batch totals must remain coherent");
        std::cout<<"PASS: aggregation, 64-bit sparse sizes, Unicode, malformed UTF-16 isolation, extensions, parallelism, reports, limits, empty/missing roots, cancellation, coherent live views";
        std::cout<<(linked?", symlink loop skipped\n":" (symlink creation unavailable; loop check skipped)\n");
        return 0;
    }catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
