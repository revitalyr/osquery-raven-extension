FROM ubuntu:19.04
ENV DEBIAN_FRONTEND noninteractive
RUN apt-get update && apt-get install -y \
    sudo \
    locales \
    git \
    wget \
    ruby \
    ruby-dev \
    python \
    python-dev \
    build-essential \
    zlib1g-dev \
    curl
# create dev user
RUN adduser --ingroup sudo --disabled-password --gecos '' dev && \
    mkdir -p /home/dev && \
    sed -i.bak 's/sudo\tALL=(ALL:ALL) ALL/sudo\tALL=(ALL:ALL) NOPASSWD: ALL/g' /etc/sudoers && \
    mkdir -p /usr/local/osquery && \
    chown -R dev /usr/local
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
USER dev
ENV HOME /home/dev
WORKDIR $HOME
RUN mkdir $HOME/osquery
RUN (bash -c "wget https://github.com/Kitware/CMake/releases/download/v3.15.3/cmake-3.15.3.tar.gz && tar -xzvf cmake-3.15.3.tar.gz && pushd cmake-3.15.3 && ./configure && sudo make install && popd && rm -rf cmake-3.15.3*")
