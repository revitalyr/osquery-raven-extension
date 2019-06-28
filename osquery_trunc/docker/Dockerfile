FROM ubuntu:18.04
ENV DEBIAN_FRONTEND noninteractive
RUN apt-get update && apt-get install -y \
    sudo \
    locales \
    git \
    wget \
    ruby \
    ruby-dev \
    python3 \
    python-dev \
    python3-distutils \
    build-essential \
    openjdk-8-jre-headless \
    clang \
    libc++-dev \
    libc++abi-dev \
    liblzma-dev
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
#install buck
RUN wget https://github.com/facebook/buck/releases/download/v2019.05.22.01/buck.2019.05.22.01_all.deb && \
    dpkg -i buck.2019.05.22.01_all.deb
USER dev
ENV HOME /home/dev
WORKDIR $HOME
RUN mkdir $HOME/osquery_trunc
COPY . osquery_trunc/
