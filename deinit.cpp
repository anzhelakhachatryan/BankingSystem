#include "bank.hpp"

#include <iostream>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

int main() {
    int fd = shm_open(SHM_NAME, O_RDWR, 0);
    if (fd == -1) {
		shm_unlink(SHM_NAME);
	    std::cout << "Bank shared memory cleaned up.\n";
    	return 0;
	}
    struct stat st;
    if (fstat(fd, &st) != 0) {
		close(fd);
		shm_unlink(SHM_NAME);
		return 0;
	}
	
	void* ptr = mmap(nullptr, st.st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
		close(fd);
		shm_unlink(SHM_NAME);
		return 0;
	}
	
	Bank* bank = (Bank*)ptr;
    
	pthread_mutex_destroy(&bank->lock);
    pthread_cond_destroy(&bank->cond_requests);
    
    munmap(ptr, st.st_size);
    close(fd);
	
	shm_unlink(SHM_NAME);
     
	std::cout << "Bank shared memory cleaned up.\n";
	return 0;

}
