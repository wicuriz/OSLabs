#include <fcntl.h>
#include <stdint.h>
#include <stdbool.h>

#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include <unistd.h>
#include <sys/fcntl.h>
#include <semaphore.h>
#include <stdio.h>
#include <sys/mman.h>
#include <signal.h>
#include <sys/syslimits.h>
#include <sys/wait.h>

#define SHM_SIZE 4096

const char SHM_NAME[] = "/shm";
const char SEM_NAME[] = "/sem";


static volatile sig_atomic_t flag = 0;

static void term(int sig) {
	(void)sig;
	flag = 1;
}
int main(void)
{
	struct sigaction sa = {0};
	sa.sa_handler = term;

	sigaction(SIGTERM, &sa, NULL);

	shm_unlink(SHM_NAME);
	sem_unlink(SEM_NAME);

	int shm = shm_open(SHM_NAME, O_CREAT | O_EXCL | O_RDWR, 0600);
	if (shm == -1) {
		perror("shm_open");
		exit(EXIT_FAILURE);
	}

	if (ftruncate(shm, SHM_SIZE) == -1) {
		const char msg[] = "error: failed to resize SHM\n";
		write(STDERR_FILENO, msg, sizeof(msg));
		_exit(EXIT_FAILURE);
	}

	char *shm_buf = mmap(NULL, SHM_SIZE, PROT_WRITE, MAP_SHARED, shm, 0);
	if (shm_buf == MAP_FAILED) {
		const char msg[] = "error: failed to map SHM\n";
		write(STDERR_FILENO, msg, sizeof(msg));
		_exit(EXIT_FAILURE);
	}

	sem_t *sem = sem_open(SEM_NAME, O_RDWR | O_CREAT | O_TRUNC, 0600, 1);
	if (sem == SEM_FAILED) {
		const char msg[] = "error: failed to create semaphore\n";
		write(STDERR_FILENO, msg, sizeof(msg));
		_exit(EXIT_FAILURE);
	}

	char file_name[NAME_MAX];
	ssize_t file_name_len = read(STDIN_FILENO, file_name, sizeof(file_name) - 1);
	if (file_name_len <= 0) {
		const char msg[] = "error: failed to read file name\n";
		write(STDERR_FILENO, msg, sizeof(msg) - 1);
		exit(EXIT_FAILURE);
	}
	if (file_name[file_name_len - 1] == '\n') {
		file_name[file_name_len - 1] = '\0';
	} else {
		file_name[file_name_len] = '\0';
	}

	pid_t client = fork();

	if (client == 0) {
		char *args[] = {"child", file_name, NULL};
		execv("./child", args);

		const char msg[] = "error: failed to exec\n";
		write(STDERR_FILENO, msg, sizeof(msg));
		_exit(EXIT_FAILURE);
	} else if (client == -1) {
		const char msg[] = "error: failed to fork\n";
		write(STDERR_FILENO, msg, sizeof(msg));
		_exit(EXIT_FAILURE);
	}

	bool running = true;
	while (running & !flag) {
		char buf[SHM_SIZE - sizeof(uint32_t) - 1];
		ssize_t bytes = read(STDIN_FILENO, buf, sizeof(buf));

		if (bytes == -1) {
			if (errno == EINTR) {
				break;
			}
			const char msg[] = "error: failed to read from standard input\n";
			write(STDERR_FILENO, msg, sizeof(msg));
			_exit(EXIT_FAILURE);
		}

		if (flag) break;

		sem_wait(sem);

		uint32_t *length = (uint32_t *)shm_buf;
		char *text = shm_buf + sizeof(uint32_t);

		if (bytes > 0) {
			*length = bytes;
			memcpy(text, buf, bytes);
			text[bytes] = '\0';

		} else {
			*length = UINT32_MAX;
			running = false;
		}

		sem_post(sem);
	}

	waitpid(client, NULL, 0);

	sem_unlink(SEM_NAME);
	sem_close(sem);
	munmap(shm_buf, SHM_SIZE);
	shm_unlink(SHM_NAME);
	close(shm);
	exit(EXIT_SUCCESS);
}