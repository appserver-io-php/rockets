# Builds rockets and starts the web server in README.md:
#   docker build -t rockets . && docker run --rm --init -p 5556:5556 rockets
FROM php:8.5-cli
RUN apt-get update -q && apt-get install -y -q --no-install-recommends libssl-dev pkg-config && rm -rf /var/lib/apt/lists/* \
 && docker-php-ext-install sockets
COPY . /rockets
WORKDIR /rockets/src
RUN phpize && ./configure --enable-rockets && make -j4 && make install && docker-php-ext-enable rockets
WORKDIR /rockets
EXPOSE 5556
CMD ["php", "README.md", "0.0.0.0"]
