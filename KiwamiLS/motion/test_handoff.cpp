#include "handoff_fixture.hpp"
int main(){
    Fixture f;
    int trials=0;
    for(int id:{213,292,295}){
        for(int frame=0;frame<=(id==295?372:175);frame++){
            for(int target:{0,64,66,71,405,480}){
                for(bool interrupted:{false,true}){
                    f.test(id,frame,target,interrupted);
                    ++trials;
                }
            }
        }
    }
    f.reject();
    std::printf("PASS %d direct / interrupted pose handoffs, 5 ownership vetoes\n",trials);
}
