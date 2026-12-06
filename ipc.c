#include <stdio.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include "shell.h"

union semun {
	int val;
	struct semid_ds *buf;
	unsigned short *array;
};

int ipc_init(Ipc *ipc)
{
	union semun arg;

	ipc->failed = NULL;
	ipc->shmid = shmget(IPC_PRIVATE, sizeof(int), IPC_CREAT | 0600);
	ipc->semid = semget(IPC_PRIVATE, 1, IPC_CREAT | 0600);
	if (ipc->shmid < 0 || ipc->semid < 0) {
		perror("seru_shell: ipc");
		ipc_cleanup(ipc);
		return -1;
	}
	ipc->failed = shmat(ipc->shmid, NULL, 0);
	arg.val = 1;
	if (ipc->failed == (void *)-1 || semctl(ipc->semid, 0, SETVAL, arg) < 0) {
		perror("seru_shell: ipc");
		ipc->failed = NULL;
		ipc_cleanup(ipc);
		return -1;
	}
	*ipc->failed = 0;
	return 0;
}

void ipc_cleanup(Ipc *ipc)
{
	if (ipc->failed != NULL)
		shmdt(ipc->failed);
	if (ipc->shmid >= 0)
		shmctl(ipc->shmid, IPC_RMID, NULL);
	if (ipc->semid >= 0)
		semctl(ipc->semid, 0, IPC_RMID);
}

void ipc_fail(Ipc *ipc)
{
	struct sembuf p = { 0, -1, SEM_UNDO }, v = { 0, 1, SEM_UNDO };

	if (semop(ipc->semid, &p, 1) < 0)
		perror("seru_shell: semop");
	(*ipc->failed)++;
	if (semop(ipc->semid, &v, 1) < 0)
		perror("seru_shell: semop");
}
