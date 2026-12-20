FROM golang:1.22-alpine AS build
WORKDIR /src
COPY . .
RUN CGO_ENABLED=0 go build -trimpath -ldflags="-s -w" -o /mhguxx-relink-hubserver .

FROM scratch
COPY --from=build /mhguxx-relink-hubserver /mhguxx-relink-hubserver
USER 65534:65534
EXPOSE 39510/tcp 39510/udp
ENTRYPOINT ["/mhguxx-relink-hubserver", "-addr", ":39510"]
