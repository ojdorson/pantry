#include "Process.h"

#include <Autolock.h>
#include <Locker.h>
#include <OS.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>


extern char** environ;


void
SyncFile(const char* path)
{
	const int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return;
	fsync(fd);
	close(fd);
}


static BLocker sLaunchLock("tool launch");


// posix_spawn() with file actions copies this whole team with vfork() on Haiku,
// and the copy can deadlock in malloc() on a lock another thread was holding.
// Without them it uses load_image(), which copies nothing. The child then
// inherits the standard descriptors, so they are swapped around the launch.
// Anything another thread printed in that moment would go to the child's pipes,
// so nothing else in the app may write to standard output.
static status_t
Launch(char* const* argv, int out, int err, pid_t& child)
{
	BAutolock locker(sLaunchLock);

	int input = open("/dev/null", O_RDONLY | O_CLOEXEC);
	if (input < 0)
		return errno;
	const int replacements[3] = { input, out, err };
	int saved[3];
	for (int i = 0; i < 3; i++)
		saved[i] = fcntl(i, F_DUPFD_CLOEXEC, 3);

	status_t status = B_OK;
	for (int i = 0; i < 3 && status == B_OK; i++) {
		if (dup2(replacements[i], i) < 0)
			status = errno;
	}
	if (status == B_OK)
		status = posix_spawnp(&child, argv[0], NULL, NULL, argv, environ);

	for (int i = 0; i < 3; i++) {
		if (saved[i] >= 0) {
			dup2(saved[i], i);
			close(saved[i]);
		} else
			close(i);
	}
	// if a standard descriptor was closed, open() may have used its number
	if (input > 2)
		close(input);
	return status;
}


status_t
RunProcess(const std::vector<BString>& arguments,
	const std::function<void(const void*, size_t)>& sink, BString* errors,
	const std::atomic<bool>* cancel)
{
	int out[2];
	int err[2];
	// close-on-exec from the start: another thread may spawn at any moment, and a
	// child that inherits a write end keeps that pipe from ever reaching its end
	if (pipe2(out, O_CLOEXEC) != 0)
		return errno;
	if (pipe2(err, O_CLOEXEC) != 0) {
		close(out[0]);
		close(out[1]);
		return errno;
	}
	std::vector<char*> argv;
	for (const BString& argument : arguments)
		argv.push_back(const_cast<char*>(argument.String()));
	argv.push_back(NULL);

	pid_t child;
	status_t result = Launch(argv.data(), out[1], err[1], child);
	close(out[1]);
	close(err[1]);
	if (result != B_OK) {
		close(out[0]);
		close(err[0]);
		return result;
	}

	// a tool runs at the priority of the thread that asked for it
	thread_info self;
	if (get_thread_info(find_thread(NULL), &self) == B_OK)
		set_thread_priority(child, self.priority);

	pollfd fds[2] = { { out[0], POLLIN, 0 }, { err[0], POLLIN, 0 } };
	char buffer[32768];
	int open = 2;
	bool canceled = false;
	while (open > 0) {
		if (cancel != NULL && *cancel && !canceled) {
			kill(child, SIGTERM);
			canceled = true;
		}
		if (poll(fds, 2, 200) <= 0)
			continue;
		for (int i = 0; i < 2; i++) {
			if (fds[i].fd < 0 || fds[i].revents == 0)
				continue;
			ssize_t bytes = read(fds[i].fd, buffer, sizeof(buffer));
			if (bytes <= 0) {
				close(fds[i].fd);
				fds[i].fd = -1;
				open--;
			} else if (i == 0) {
				if (sink)
					sink(buffer, bytes);
			} else if (errors != NULL) {
				errors->Append(buffer, bytes);
				if (errors->Length() > 4096)
					errors->Remove(0, errors->Length() - 4096);
			}
		}
	}

	int status = 0;
	while (waitpid(child, &status, 0) < 0 && errno == EINTR)
		;
	if (canceled)
		return B_CANCELED;
	return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? B_OK : B_ERROR;
}
