ARG BASE_IMAGE=localhost/zalos-fedora:44
FROM ${BASE_IMAGE}

COPY . /workspace/
WORKDIR /workspace
