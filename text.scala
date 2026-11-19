import ifj26.*

@main def runFoo(): Unit =
  var x = 5
  if x < 0 then
    print("negative")
  else if x == 0 then
    print("zero")
  else
    print("mojaric")
  return 1
