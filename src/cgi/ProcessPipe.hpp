#ifndef PROCESS_PIPE_HPP
# define PROCESS_PIPE_HPP

class ProcessPipe
{
	public:
		enum End { Read, Write };

		ProcessPipe();
		~ProcessPipe();

		void Open(const char* error);
		void PrepareParentEnd(End end);
		void ConnectChildEnd(End end, int standardFd);
		int ReleaseParentEnd(End end);

	private:
		ProcessPipe(const ProcessPipe&);
		ProcessPipe& operator=(const ProcessPipe&);

		static End Opposite(End end);
		void Close(End end);

		int _fds[2];
};

#endif
