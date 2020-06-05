FROM ubuntu:19.10
ENV DEBIAN_FRONTEND noninteractive
RUN apt-get update && apt-get install -y \
    sudo \
    locales \
    git \
    wget \
    curl \
    autoconf \
    autopoint \
    libtool \
    pkg-config \
    bison \
    flex \
    make \
    python3 \
    python3-distutils \
    cppcheck \
    xz-utils
# create dev user
RUN adduser --ingroup sudo --disabled-password --gecos '' dev && \
    mkdir -p /home/dev && \
    sed -i.bak 's/sudo\tALL=(ALL:ALL) ALL/sudo\tALL=(ALL:ALL) NOPASSWD: ALL/g' /etc/sudoers
# fix locales
RUN \
    locale-gen en_US.UTF-8 && \
    localedef en_US.UTF-8 -i en_US -fUTF-8 && \
    dpkg-reconfigure locales && \
    echo "LANG=en_US.UTF-8" >> /etc/default/locale && \
    echo "LANGUAGE=en_US.UTF-8" >> /etc/default/locale && \
    echo "LC_ALL=en_US.UTF-8" >> /etc/default/locale && \
    export LANG=en_US.UTF-8 && \
    export LANGUAGE=en_US.UTF-8 && \
    export LC_ALL=en_US.UTF-8 && \
    LANG=en_US.UTF-8 && \
    LANGUAGE=en_US.UTF-8 && \
    LC_ALL=en_US.UTF-8 && \
    echo "en_US.UTF-8 UTF-8" > /etc/locale.gen && \
    locale-gen
# install cmake
RUN (bash -c "cd /tmp && wget https://github.com/Kitware/CMake/releases/download/v3.17.1/cmake-3.17.1-Linux-x86_64.sh -O cmake.sh && chmod +x ./cmake.sh && ./cmake.sh --skip-license --prefix=/usr/local && rm -f cmake.sh")
# install osquery-toolchain
RUN (bash -c "cd /tmp && wget https://github.com/osquery/osquery-toolchain/releases/download/1.1.0/osquery-toolchain-1.1.0-x86_64.tar.xz -O osquery-toolchain.tar.xz && tar xvf osquery-toolchain.tar.xz -C /usr/local")
USER dev
ENV HOME /home/dev
WORKDIR $HOME
RUN mkdir $HOME/osquery
