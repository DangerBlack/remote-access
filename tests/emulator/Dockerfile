FROM python:3.11-slim-bookworm
RUN apt-get update -qq && apt-get install -y -qq libpcap0.8 libsdl2-2.0-0 libgl1 libglib2.0-0 libsoundtouch1 libagg2 libopenal1 >/dev/null
RUN pip install -q py-desmume pillow
