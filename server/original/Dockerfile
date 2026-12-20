FROM golang:1.22-alpine AS build
WORKDIR /src
COPY . .
RUN CGO_ENABLED=0 go build -trimpath -ldflags="-s -w" -o /mhguxx-relunk-hubserver .

FROM scratch
COPY --from=build /mhguxx-relunk-hubserver /mhguxx-relunk-hubserver
USER 65534:65534
EXPOSE 39510/tcp 39510/udp
ENTRYPOINT ["/mhguxx-relunk-hubserver", "-addr", ":39510"]
