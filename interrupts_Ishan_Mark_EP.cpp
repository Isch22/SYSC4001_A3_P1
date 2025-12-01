/**
 * @file interrupts.cpp
 * @author Sasisekhar Govind
 * @brief template main.cpp file for Assignment 3 Part 1 of SYSC4001
 * 
 * @author Ishan Chandra 101267182
 * @author Mark Osborne
 * 
 * @brief part 1 solution from template
 *
 */

#include <interrupts_Ishan_Mark.hpp>

void FCFS(std::vector<PCB> &ready_queue) {
    std::sort( 
                ready_queue.begin(),
                ready_queue.end(),
                []( const PCB &first, const PCB &second ){
                    return (first.arrival_time > second.arrival_time); 
                } 
            );
}

std::tuple<std::string /* add std::string for bonus mark */ > run_simulation(std::vector<PCB> list_processes) {

    std::vector<PCB> ready_queue;   //The ready queue of processes
    std::vector<PCB> wait_queue;    //The wait queue of processes
    std::vector<PCB> job_list;      //A list to keep track of all the processes. This is similar
                                    //to the "Process, Arrival time, Burst time" table that you
                                    //see in questions. You don't need to use it, I put it here
                                    //to make the code easier :).

    std::vector<unsigned int> io_done_time;

    unsigned int current_time = 0;
    PCB running;

    //Initialize an empty running process
    idle_CPU(running);

    std::string execution_status;

    //make the output table (the header row)
    execution_status = print_exec_header();

    //Loop while till there are no ready or waiting processes.
    //This is the main reason I have job_list, you don't have to use it.
    while(!all_process_terminated(job_list) || job_list.empty()) {

        //Inside this loop, there are three things you must do:
        // 1) Populate the ready queue with processes as they arrive
        // 2) Manage the wait queue
        // 3) Schedule processes from the ready queue

        //Population of ready queue is given to you as an example.
        //Go through the list of proceeses
        for(auto &process : list_processes) {
            if(process.arrival_time == current_time) {//check if the AT = current time
                //if so, assign memory and put the process into the ready queue
                assign_memory(process);

                process.state = READY;  //Set the process state to READY
                ready_queue.push_back(process); //Add the process to the ready queue
                job_list.push_back(process); //Add it to the list of processes

                execution_status += print_exec_status(current_time, process.PID, NEW, READY);
            }
        }

        ///////////////////////MANAGE WAIT QUEUE/////////////////////////
        //This mainly involves keeping track of how long a process must remain in the ready queue
        for (std::size_t i = 0; i < wait_queue.size(); /* manual increment */) {
            if (io_done_time[i] == current_time) {
                PCB p = wait_queue[i];

                // when I/O done, moves from waiting to ready
                execution_status += print_exec_status(current_time, p.PID, WAITING, READY);

                p.state = READY;
                ready_queue.push_back(p);
                sync_queue(job_list, p);

                // remove from both wait_queue and io_done_time
                wait_queue.erase(wait_queue.begin() + i);
                io_done_time.erase(io_done_time.begin() + i);
            } else {
                ++i;
            }
        }
        /////////////////////////////////////////////////////////////////

        //////////////////////////SCHEDULER//////////////////////////////
        
        //Scheduling using External Priorities
        
        if (running.state != RUNNING) {
            if (!ready_queue.empty()) {
                
                //sorted such that smallest PID is at the back

                std::sort(
                    ready_queue.begin(),
                    ready_queue.end(),
                    [](const PCB &a, const PCB &b) {
                        if (a.PID != b.PID) {
                            // smaller PID = higher external priority
                            return a.PID > b.PID;
                        }
                        // tie-break: earlier arrival first
                        return a.arrival_time > b.arrival_time;
                    }
                );

                PCB next = ready_queue.back();
                ready_queue.pop_back();

                execution_status += print_exec_status(current_time, next.PID, READY, RUNNING);

                if (next.start_time == -1) {
                    next.start_time = (int)current_time;
                }
                next.state = RUNNING;

                running = next;
                sync_queue(job_list, running);
            }
        }

        // 2) Execute 1 ms on the CPU for the current RUNNING process.
        if (running.state == RUNNING) {
            // Consume 1 ms of CPU time
            if (running.remaining_time > 0) {
                running.remaining_time--;
            }

            unsigned int event_time = current_time + 1;  // end of this 1 ms
            bool finished = (running.remaining_time == 0);

            if (finished) {
                // RUNNING -> TERMINATED at the end of this 1 ms
                execution_status += print_exec_status(event_time, running.PID, RUNNING, TERMINATED);
                terminate_process(running, job_list);
                idle_CPU(running);
            } else {
                // Check if this ms completed an I/O period
                if (running.io_freq > 0) {
                    unsigned int cpu_executed =
                        running.processing_time - running.remaining_time;

                    if (cpu_executed % running.io_freq == 0) {
                        // Request I/O: RUNNING -> WAITING at event_time
                        execution_status += print_exec_status(event_time, running.PID, RUNNING, WAITING);

                        running.state = WAITING;
                        sync_queue(job_list, running);

                        // I/O starts at event_time and lasts io_duration ms
                        unsigned int done_time = event_time + running.io_duration;
                        wait_queue.push_back(running);
                        io_done_time.push_back(done_time);

                        // CPU becomes idle
                        idle_CPU(running);
                    } else {
                        // Still running, just sync PCB state
                        sync_queue(job_list, running);
                    }
                } else {
                    // No I/O for this process
                    sync_queue(job_list, running);
                }
            }
        }
        /////////////////////////////////////////////////////////////////

        // incriment time by 1ms
        current_time++;
        /////////////////////////////////////////////////////////////////

    }
    
    //Close the output table
    execution_status += print_exec_footer();

    return std::make_tuple(execution_status);
}


int main(int argc, char** argv) {

    //Get the input file from the user
    if(argc != 2) {
        std::cout << "ERROR!\nExpected 1 argument, received " << argc - 1 << std::endl;
        std::cout << "To run the program, do: ./interrutps <your_input_file.txt>" << std::endl;
        return -1;
    }

    //Open the input file
    auto file_name = argv[1];
    std::ifstream input_file;
    input_file.open(file_name);

    //Ensure that the file actually opens
    if (!input_file.is_open()) {
        std::cerr << "Error: Unable to open file: " << file_name << std::endl;
        return -1;
    }

    //Parse the entire input file and populate a vector of PCBs.
    //To do so, the add_process() helper function is used (see include file).
    std::string line;
    std::vector<PCB> list_process;
    while(std::getline(input_file, line)) {
        auto input_tokens = split_delim(line, ", ");
        auto new_process = add_process(input_tokens);
        list_process.push_back(new_process);
    }
    input_file.close();

    //With the list of processes, run the simulation
    auto [exec] = run_simulation(list_process);

    write_output(exec, "execution.txt");

    return 0;
}