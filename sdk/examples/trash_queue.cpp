#include <cydsize/trash.hpp>
#include <chrono>
#include <iostream>
#include <thread>

// Inspect the queue from an independent SDK consumer; this example never
// enqueues file operations. Pass a dedicated writable history directory.
int wmain(int argc,wchar_t**argv){
    if(argc!=2){std::cerr<<"Usage: cydsize-trash-sdk-example HISTORY_DIRECTORY\n";return 1;}
    cydsize::TrashQueue queue(argv[1]);
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    while(std::chrono::steady_clock::now()<deadline){
        const auto view=queue.snapshot();
        if(view.ready){
            if(!view.storage_error.empty()){std::cerr<<view.storage_error<<'\n';return 1;}
            std::cout<<"History ready: "<<view.entries.size()<<" records\n";return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return 1;
}
