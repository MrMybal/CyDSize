#include "../src/explorer_model.hpp"
#include <iostream>
#include <stdexcept>
#include <cmath>

using namespace cydsize;
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
int main() {
    try {
        ScanResult result;
        auto add = [&](NodeId parent, const char* name, bool directory, std::uint64_t bytes) {
            Node node; node.parent=parent; node.name=name; node.directory=directory; node.bytes=bytes;
            const auto id=static_cast<NodeId>(result.nodes.size()); result.nodes.push_back(node);
            if(parent!=no_node)result.nodes[parent].children.push_back(id);
            return id;
        };
        add(no_node,"Root",true,1000); // 0
        add(0,"Images",true,200);      // 1
        add(1,"Nested",true,100);      // 2
        add(2,"photo.PNG",false,60);   // 3
        add(1,"readme",false,40);      // 4
        add(0,"Other",true,800);       // 5
        add(5,"photo.txt",false,800);  // 6
        add(1,"other.jpg",false,100);  // 7
        explorer_model::Navigation nav;
        require(!nav.back(result),"Root has no back target");
        require(nav.open(result,1)&&nav.open(result,2),"Enter nested folders");
        require(nav.back(result)&&nav.current==1,"Back returns to previous folder");
        require(nav.back(result)&&nav.current==0&&!nav.back(result),"Back reaches root safely");
        require(!nav.open(result,3)&&!nav.open(result,999),"Files and invalid nodes cannot be entered");
        result.nodes[2].reparse=true;require(!nav.open(result,2),"Reparse folders cannot be entered");result.nodes[2].reparse=false;
        require(nav.open(result,1)&&nav.open(result,0)&&nav.back(result)&&nav.current==1,"Home remembers previous folder");
        nav.reset();require(nav.current==0&&nav.previous.empty(),"Rescan clears navigation history");
        require(std::abs(explorer_model::share(result,3,2)-.6)<1e-9,"Share uses opened folder, not disk total");
        require(std::abs(explorer_model::share(result,3,0)-.06)<1e-9,"Tree root share remains scan-relative");
        result.nodes[2].bytes=0;require(explorer_model::share(result,3,2)==0,"Empty folder avoids division by zero");result.nodes[2].bytes=100;
        explorer_model::Filter filter{"PHOTO",{".png",".jpg"}};
        explorer_model::FilterIndex index(result.nodes.size(),filter);
        require(!index.step(result,1)&&index.remaining==7,"Filter advances in bounded batches");
        while(!index.step(result,2)){}
        require(index.mask[3]&&index.mask[2]&&index.mask[1]&&index.mask[0],"Matching files retain complete ancestor paths");
        require(!index.mask[5]&&!index.mask[6]&&!index.mask[7],"Name and type are AND; unrelated folders disappear");
        explorer_model::FilterIndex multiple(result.nodes.size(),{"",{".png",".jpg","(none)"}});
        multiple.step(result,100);
        require(multiple.mask[3]&&multiple.mask[4]&&multiple.mask[7]&&!multiple.mask[6],"Multiple extensions are OR, including extensionless files");
        require(explorer_model::extension("PHOTO.PNG")==".png"&&explorer_model::extension(".gitignore")=="(none)"&&explorer_model::extension("trailing.")=="(none)","Extension keys match scanner normalization");
        explorer_model::Filter reset;require(!reset.active()&&reset.matches(result.nodes[6]),"Reset restores unfiltered files");
        NodeId parent = 0;
        for (unsigned level = 1; level <= 80; ++level) parent = add(parent,"nested",true,1);
        const auto deep_file = add(parent,"wanted.txt",false,1);
        const auto sibling = add(0,"wanted.txt",false,2);
        explorer_model::FilterIndex deep_filter(result.nodes.size(),{"wanted",{}});
        deep_filter.step(result,result.nodes.size());
        std::vector<std::pair<NodeId,unsigned>> hits;
        explorer_model::visit_tree(0, [&](NodeId id, unsigned depth) -> const std::vector<NodeId>* {
            if (!deep_filter.mask[id]) return nullptr;
            if (!result.nodes[id].directory) hits.emplace_back(id,depth);
            return &result.nodes[id].children;
        });
        require(hits == std::vector<std::pair<NodeId,unsigned>>{{deep_file,81},{sibling,1}},
                "Filtered tree must visit deep results and resume at the next sibling");
        std::cout<<"PASS: folder navigation, percentages, filters and deep tree traversal\n";
        return 0;
    } catch(const std::exception& error) {std::cerr<<"FAIL: "<<error.what()<<'\n';return 1;}
}
