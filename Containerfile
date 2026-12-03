FROM registry.access.redhat.com/ubi9/ubi

RUN dnf -y install gcc make strace procps-ng && dnf clean all

WORKDIR /src
COPY . .
RUN make clean && make && make test

CMD ["./seru_shell"]
